/* SPDX-License-Identifier: LGPL-2.1-or-later
 *
 * FlexPlayer GLES2 renderer.
 *
 * This backend deliberately uses only OpenGL ES 2.0 / GLSL ES 1.00:
 *   - no VAO, PBO, sync objects, integer textures, texelFetch or ES3 formats;
 *   - YUV planes use GL_LUMINANCE / GL_LUMINANCE_ALPHA;
 *   - frame row-strides are repacked on the CPU because ES2 has no
 *     GL_UNPACK_ROW_LENGTH;
 *   - 10-bit and non-planar input formats are converted to 8-bit YUV420P
 *     with libswscale before upload.
 *
 * The public interface is declared in fl_gles2_renderer.h. MediaCodec is
 * intentionally unsupported by this backend.
 */

#include "fl_gles_renderer.h"

#include "libavutil/frame.h"
#include "libavutil/imgutils.h"
#include "libavutil/pixdesc.h"
#include "libavutil/pixfmt.h"
#include "libswscale/swscale.h"
#include "libavcodec/mediacodec.h"
#include "../ijksdl_android_jni.h"

#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <android/log.h>
#include <android/native_window.h>

#include <errno.h>
#include <limits.h>
#include <math.h>
#include <pthread.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define LOG_TAG "FLGLES2Renderer"
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)
#define LOGW(...) __android_log_print(ANDROID_LOG_WARN,  LOG_TAG, __VA_ARGS__)
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO,  LOG_TAG, __VA_ARGS__)

#define FL_PI 3.14159265358979323846
#define FL_MAX_DIMENSION 32768
#ifndef GL_TEXTURE_EXTERNAL_OES
#define GL_TEXTURE_EXTERNAL_OES 0x8D65
#endif

typedef struct FLGLES2Texture FLGLES2Texture;
typedef struct FLGLES2FBO FLGLES2FBO;

struct FLGLES2Texture {
    FLGLES2Renderer *renderer;
    GLuint texture;
    uint8_t *indices;              /* CPU copy for A8/palette overlays. */
};

struct FLGLES2FBO {
    FLGLES2Renderer *renderer;
    GLuint framebuffer;
    SDL_TextureOverlay *texture;
    int drawing;
};

struct FLGLES2Renderer {
    pthread_mutex_t mutex;         /* Recursive: callbacks may re-enter. */
    int refs;
    int dead;
    int depth;

    EGLDisplay display;
    EGLConfig config;
    EGLContext context;
    EGLSurface pbuffer;
    EGLSurface window_surface;
    ANativeWindow *window;

    GLuint video_program;
    GLuint rgba_program;
    GLuint blur_program;
    GLuint oes_program;
    GLuint vertex_buffer;
    GLuint plane[3];
    GLuint external_texture;
    float tex_matrix[16];
    uint8_t *pack_buf;
    size_t pack_cap;
    GLuint background_src_texture;
    GLuint background_texture;
    GLuint blur_texture[2];
    GLuint blur_fbo[2];

    int video_width;
    int video_height;
    enum AVPixelFormat video_format;
    int have_frame;
    int display_width;
    int display_height;
    int frame_disp_w;
    int frame_disp_h;
    int sar_num;
    int sar_den;
    int rotate_degrees;
    float manual_rotation[3];
    int scaling_mode;

    float brightness;
    float saturation;
    float contrast;
    float background_color[3];

    float yuv_matrix[9];
    float yuv_offset[3];
    float yuv_scale[3];

    int hdr_content;
    int hdr_transfer;
    int hdr_display_active;
    int allow_hdr_display;
    int fragment_highp;

    struct SwsContext *sws;
    AVFrame *converted;

    SDL_GPU *gpu;
    int gpu_exported;
    SDL_TextureOverlay *subtitle;

    uint8_t *background_pixels;
    int background_width;
    int background_height;
    int background_dirty;
    int blur_iterations;
    float blur_sigma;

    int background_enabled;
    int last_frame_valid;

    AVFrame *mc_last;
    unsigned long oes_frames;
    unsigned long cpu_uploads;
    int mc_failed;
    jclass mc_class;
    jobject mc_helper;
    jobject mc_surface;
    jfloatArray mc_matrix;
    jmethodID mc_latch;
    jmethodID mc_release;
};

/* ------------------------------------------------------------------------- */
/* GLES2 shaders: ESSL 1.00 only.                                             */
/* ------------------------------------------------------------------------- */

static const char *vertex_shader_100 =
        "attribute vec2 aPosition;\n"
        "attribute vec2 aTexCoord;\n"
        "uniform mat3 uTransform;\n"
        "varying vec2 vTexCoord;\n"
        "void main() {\n"
        "  vec3 p = uTransform * vec3(aPosition, 1.0);\n"
        "  gl_Position = vec4(p.xy, 0.0, 1.0);\n"
        "  vTexCoord = aTexCoord;\n"
        "}\n";

static const char *external_shader_100 =
        "#extension GL_OES_EGL_image_external : require\n"
        "precision highp float;\n"
        "varying vec2 vTexCoord;\n"
        "uniform samplerExternalOES uImage;\n"
        "uniform mat4 uTexMatrix;\n"
        "uniform vec3 uAdjust;\n"
        "void main() {\n"
        "  vec2 coord = (uTexMatrix * vec4(vTexCoord.x, 1.0 - vTexCoord.y, 0.0, 1.0)).xy;\n"
        "  vec3 rgb = texture2D(uImage, coord).rgb;\n"
        "  rgb = (rgb - vec3(0.5)) * uAdjust.z + vec3(0.5);\n"
        "  rgb += vec3((0.75 * uAdjust.x - 0.5) / 2.5 - 0.1);\n"
        "  float l = dot(rgb, vec3(0.299, 0.587, 0.114));\n"
        "  rgb = vec3(l) + uAdjust.y * (rgb - vec3(l));\n"
        "  gl_FragColor = vec4(clamp(rgb, 0.0, 1.0), 1.0);\n"
        "}\n";

static const char *video_shader_100 =
        "precision mediump float;\n"
        "varying vec2 vTexCoord;\n"
        "uniform sampler2D uY;\n"
        "uniform sampler2D uU;\n"
        "uniform sampler2D uV;\n"
        "uniform sampler2D uUV;\n"
        "uniform int uNV12;\n"
        "uniform int uHDR;\n"
        "uniform int uTransfer;\n"
        "uniform mat3 uColorMatrix;\n"
        "uniform vec3 uColorOffset;\n"
        "uniform vec3 uColorScale;\n"
        "uniform vec3 uAdjust;\n"
        "float pq_eotf(float x) {\n"
        "  float p = pow(max(x, 0.0), 1.0 / 78.84375);\n"
        "  return pow(max(p - 0.8359375, 0.0) / max(18.8515625 - 18.6875 * p, 1e-30), 1.0 / 0.1593017578125);\n"
        "}\n"
        "float hlg_eotf(float x) {\n"
        "  x = max(x, 0.0);\n"
        "  return pow(x <= 0.5 ? x * x / 3.0 : (exp((x - 0.55991073) / 0.17883277) + 0.28466892) / 12.0, 1.2);\n"
        "}\n"
        "float hable_tonemap(float x) {\n"
        "  return ((x * (0.15 * x + 0.05) + 0.004) / (x * (0.15 * x + 0.5) + 0.06)) - 0.02 / 0.3;\n"
        "}\n"
        "void main() {\n"
        "  float y = texture2D(uY, vTexCoord).r;\n"
        "  vec2 uv;\n"
        "  if (uNV12 != 0) {\n"
        "    vec4 c = texture2D(uUV, vTexCoord);\n"
        "    uv = vec2(c.r, c.a);\n"
        "  } else {\n"
        "    uv = vec2(texture2D(uU, vTexCoord).r,\n"
        "              texture2D(uV, vTexCoord).r);\n"
        "  }\n"
        "  vec3 yuv = (vec3(y, uv) + uColorOffset) * uColorScale;\n"
        "  vec3 rgb = uColorMatrix * yuv;\n"
        "  if (uHDR != 0) {\n"
        "    vec3 v = max(rgb, vec3(0.0));\n"
        "    if (uTransfer == 1) v = vec3(pq_eotf(v.r), pq_eotf(v.g), pq_eotf(v.b)) * 200.0;\n"
        "    else if (uTransfer == 2) v = vec3(hlg_eotf(v.r), hlg_eotf(v.g), hlg_eotf(v.b)) * 20.0;\n"
        "    else v = pow(v, vec3(2.2));\n"
        "    v = mat3(1.660642, -0.124555, -0.018174,\n"
        "             -0.587719, 1.132951, -0.100571,\n"
        "             -0.072778, -0.008313, 1.118771) * v;\n"
        "    float s = max(max(max(v.r, v.g), v.b), 1e-6);\n"
        "    rgb = v * (hable_tonemap(s) / hable_tonemap(20.0)) / s;\n"
        "  }\n"
        "  rgb = (rgb - vec3(0.5)) * uAdjust.z + vec3(0.5);\n"
        "  rgb += vec3((0.75 * uAdjust.x - 0.5) / 2.5 - 0.1);\n"
        "  float l = dot(rgb, vec3(0.299, 0.587, 0.114));\n"
        "  rgb = vec3(l) + uAdjust.y * (rgb - vec3(l));\n"
        "  gl_FragColor = vec4(clamp(rgb, 0.0, 1.0), 1.0);\n"
        "}\n";

static const char *rgba_shader_100 =
        "precision mediump float;\n"
        "varying vec2 vTexCoord;\n"
        "uniform sampler2D uImage;\n"
        "void main() { gl_FragColor = texture2D(uImage, vTexCoord); }\n";

static const char *blur_shader_100 =
        "precision mediump float;\n"
        "varying vec2 vTexCoord;\n"
        "uniform sampler2D uImage;\n"
        "uniform vec2 uStep;\n"
        "uniform float uSigma;\n"
        "void main() {\n"
        "  vec4 sum = vec4(0.0); float total = 0.0;\n"
        "  for (int i = -12; i <= 12; ++i) {\n"
        "    float x = float(i);\n"
        "    float w = exp(-0.5 * x * x / max(uSigma * uSigma, 0.01));\n"
        "    sum += texture2D(uImage, vTexCoord + x * uStep) * w;\n"
        "    total += w;\n"
        "  }\n"
        "  gl_FragColor = sum / max(total, 0.0001);\n"
        "}\n";

static const GLfloat quad_vertices[] = {
        /* x, y, u, v */
        -1.f, -1.f, 0.f, 1.f,
        1.f, -1.f, 1.f, 1.f,
        -1.f,  1.f, 0.f, 0.f,
        1.f,  1.f, 1.f, 0.f
};

static int valid_dimensions(int w, int h)
{
    return w > 0 && h > 0 && w <= FL_MAX_DIMENSION &&
           h <= FL_MAX_DIMENSION && (size_t)w <= SIZE_MAX / (size_t)h / 4;
}

static GLuint compile_shader(GLenum type, const char *source)
{
    GLuint shader = glCreateShader(type);
    GLint ok = GL_FALSE;
    if (!shader)
        return 0;
    glShaderSource(shader, 1, &source, NULL);
    glCompileShader(shader);
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[2048];
        GLsizei n = 0;
        glGetShaderInfoLog(shader, sizeof(log), &n, log);
        LOGE("shader compile failed: %.*s", (int)n, log);
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

static GLuint link_program(const char *fragment_source)
{
    GLuint vs = compile_shader(GL_VERTEX_SHADER, vertex_shader_100);
    GLuint fl = compile_shader(GL_FRAGMENT_SHADER, fragment_source);
    GLuint program = 0;
    GLint ok = GL_FALSE;

    if (!vs || !fl)
        goto done;

    program = glCreateProgram();
    if (!program)
        goto done;

    glAttachShader(program, vs);
    glAttachShader(program, fl);
    glBindAttribLocation(program, 0, "aPosition");
    glBindAttribLocation(program, 1, "aTexCoord");
    glLinkProgram(program);
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[2048];
        GLsizei n = 0;
        glGetProgramInfoLog(program, sizeof(log), &n, log);
        LOGE("program link failed: %.*s", (int)n, log);
        glDeleteProgram(program);
        program = 0;
    }

    done:
    if (vs) glDeleteShader(vs);
    if (fl) glDeleteShader(fl);
    return program;
}

#include "fl_gles_mediacodec.inc"

static GLuint create_gl_texture(GLenum format, int w, int h,
                                GLenum filter, const void *pixels)
{
    GLuint texture = 0;
    GLint max_size = 0;

    if (!valid_dimensions(w, h))
        return 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &max_size);
    if (w > max_size || h > max_size)
        return 0;

    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, format, w, h, 0, format,
                 GL_UNSIGNED_BYTE, pixels);
    if (glGetError() != GL_NO_ERROR) {
        glDeleteTextures(1, &texture);
        return 0;
    }
    return texture;
}

/* ------------------------------------------------------------------------- */
/* EGL/context lifetime.                                                      */
/* ------------------------------------------------------------------------- */

static int renderer_enter(FLGLES2Renderer *r)
{
    if (!r)
        return 0;

    pthread_mutex_lock(&r->mutex);

    if (r->dead || r->context == EGL_NO_CONTEXT) {
        pthread_mutex_unlock(&r->mutex);
        return 0;
    }

    if (r->depth == 0) {
        if (!eglMakeCurrent(r->display, r->pbuffer, r->pbuffer, r->context)) {
            EGLint error = eglGetError();

            LOGE("[GLES2] renderer_enter failed: "
                 "surface=%p error=0x%x", r->pbuffer, error);

            pthread_mutex_unlock(&r->mutex);
            return 0;
        }
    }

    ++r->depth;
    return 1;
}

static void renderer_leave(FLGLES2Renderer *r)
{
    if (!r)
        return;
    if (--r->depth == 0) {
        glFlush();
        eglMakeCurrent(r->display, EGL_NO_SURFACE, EGL_NO_SURFACE,
                       EGL_NO_CONTEXT);
    }
    pthread_mutex_unlock(&r->mutex);
}

static void renderer_ref(FLGLES2Renderer *r)
{
    pthread_mutex_lock(&r->mutex);
    ++r->refs;
    pthread_mutex_unlock(&r->mutex);
}

static void renderer_unref(FLGLES2Renderer *r)
{
    int release;
    pthread_mutex_lock(&r->mutex);
    release = (--r->refs == 0);
    pthread_mutex_unlock(&r->mutex);
    if (release) {
        pthread_mutex_destroy(&r->mutex);
        free(r);
    }
}

static int init_egl(FLGLES2Renderer *r)
{
    EGLint config_attrs[] = {
            EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8,
            EGL_ALPHA_SIZE, 8, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
            EGL_SURFACE_TYPE, EGL_PBUFFER_BIT | EGL_WINDOW_BIT, EGL_NONE
    };
    EGLint context_attrs[] = { EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE };
    EGLint pbuffer_attrs[] = { EGL_WIDTH, 1, EGL_HEIGHT, 1, EGL_NONE };
    EGLint count = 0;

    r->display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (r->display == EGL_NO_DISPLAY || !eglInitialize(r->display, NULL, NULL))
        return -1;
    if (!eglChooseConfig(r->display, config_attrs, &r->config, 1, &count) ||
        count != 1)
        return -1;

    r->context = eglCreateContext(r->display, r->config,
                                  EGL_NO_CONTEXT, context_attrs);
    if (r->context == EGL_NO_CONTEXT)
        return -1;

    r->pbuffer = eglCreatePbufferSurface(r->display, r->config, pbuffer_attrs);
    if (r->pbuffer == EGL_NO_SURFACE)
        return -1;

    if (!eglMakeCurrent(r->display, r->pbuffer, r->pbuffer, r->context))
        return -1;

    const char *extensions = (const char *)glGetString(GL_EXTENSIONS);
    (void)extensions;

    GLint range[2] = {0, 0};
    GLint precision = 0;
    glGetShaderPrecisionFormat(GL_FRAGMENT_SHADER, GL_HIGH_FLOAT,
                               range, &precision);
    r->fragment_highp = precision > 0;

    r->video_program = link_program(video_shader_100);
    r->rgba_program = link_program(rgba_shader_100);
    r->blur_program = link_program(blur_shader_100);
    if (!r->video_program || !r->rgba_program)
        return -1;

    int ext_oes = has_es2_extension("GL_OES_EGL_image_external");
    if (ext_oes)
        r->oes_program = link_program(external_shader_100);
    int codec_ready = mc2_init(r);
    LOGI("[GLES2] OES setup: ext=%d program=%u mediacodec=%d", ext_oes, r->oes_program, codec_ready);
    glGetError();

    glGenBuffers(1, &r->vertex_buffer);
    glBindBuffer(GL_ARRAY_BUFFER, r->vertex_buffer);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad_vertices), quad_vertices,
                 GL_STATIC_DRAW);

    glGenTextures(3, r->plane);
    glBindTexture(GL_TEXTURE_2D, r->plane[0]);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    for (int i = 1; i < 3; ++i) {
        glBindTexture(GL_TEXTURE_2D, r->plane[i]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    eglMakeCurrent(r->display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    return 0;
}

/* ------------------------------------------------------------------------- */
/* CPU upload helpers and color metadata.                                     */
/* ------------------------------------------------------------------------- */

static int upload_plane(FLGLES2Renderer *r, GLuint texture, GLenum format,
                        int width, int height, int reallocate,
                        const uint8_t *source, int stride, int bytes_per_pixel)
{
    size_t row_bytes;
    size_t total;

    if (!source || width <= 0 || height <= 0 || stride == INT_MIN)
        return -1;
    row_bytes = (size_t)width * bytes_per_pixel;
    if ((size_t)abs(stride) < row_bytes || row_bytes > SIZE_MAX / height)
        return -1;

    glBindTexture(GL_TEXTURE_2D, texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

    if (reallocate) {
        glTexImage2D(GL_TEXTURE_2D, 0, (GLint)format, width, height, 0, format,
                     GL_UNSIGNED_BYTE, NULL);
    }

    if (stride == (int)row_bytes) {
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width, height, format,
                        GL_UNSIGNED_BYTE, source);
    } else {
        total = row_bytes * height;
        if (r->pack_cap < total) {
            uint8_t *nb = (uint8_t *)realloc(r->pack_buf, total);
            if (!nb)
                return -1;
            r->pack_buf = nb;
            r->pack_cap = total;
        }
        for (int y = 0; y < height; ++y) {
            const uint8_t *row = source + (ptrdiff_t)y * stride;
            memcpy(r->pack_buf + (size_t)y * row_bytes, row, row_bytes);
        }
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width, height, format,
                        GL_UNSIGNED_BYTE, r->pack_buf);
    }
    return glGetError() == GL_NO_ERROR ? 0 : -1;
}

static void set_color_metadata(FLGLES2Renderer *r, const AVFrame *frame)
{
    int full = frame->color_range == AVCOL_RANGE_JPEG;
    enum AVColorSpace cs = frame->colorspace;

    /* Matrix coefficients map normalized Y'CbCr to nonlinear R'G'B'. */
    if (cs == AVCOL_SPC_BT709 || cs == AVCOL_SPC_BT2020_NCL ||
        cs == AVCOL_SPC_BT2020_CL) {
        const float m[9] = {
                1.0f, 1.0f, 1.0f,
                0.0f, -0.187324f, 1.8556f,
                1.5748f, -0.468124f, 0.0f
        };
        memcpy(r->yuv_matrix, m, sizeof(m));
    } else {
        const float m[9] = {
                1.0f, 1.0f, 1.0f,
                0.0f, -0.344136f, 1.772f,
                1.402f, -0.714136f, 0.0f
        };
        memcpy(r->yuv_matrix, m, sizeof(m));
    }

    if (full) {
        r->yuv_offset[0] = 0.f;
        r->yuv_offset[1] = -0.5f;
        r->yuv_offset[2] = -0.5f;
        r->yuv_scale[0] = r->yuv_scale[1] = r->yuv_scale[2] = 1.f;
    } else {
        r->yuv_offset[0] = -16.f / 255.f;
        r->yuv_offset[1] = -128.f / 255.f;
        r->yuv_offset[2] = -128.f / 255.f;
        r->yuv_scale[0] = 255.f / 219.f;
        r->yuv_scale[1] = r->yuv_scale[2] = 255.f / 224.f;
    }

    r->hdr_content =  frame->color_primaries == AVCOL_PRI_BT2020 ||
            frame->color_trc == AVCOL_TRC_SMPTE2084 ||
            frame->color_trc == AVCOL_TRC_ARIB_STD_B67 ||
            cs == AVCOL_SPC_BT2020_NCL || cs == AVCOL_SPC_BT2020_CL;

    r->hdr_transfer = frame->color_trc == AVCOL_TRC_SMPTE2084 ? 1 : (frame->color_trc == AVCOL_TRC_ARIB_STD_B67 ? 2 : 0);
    /* GLES2 has no 10-bit/HDR swapchain contract; always output SDR via tone mapping. */
    r->hdr_display_active = 0;
}

static int ensure_converted_frame(FLGLES2Renderer *r, const AVFrame *input)
{
    enum AVPixelFormat dst_fmt = AV_PIX_FMT_YUV420P;

    if (!r->converted) {
        r->converted = av_frame_alloc();
        if (!r->converted)
            return -1;
    }

    if (input->format == AV_PIX_FMT_YUV420P ||
        input->format == AV_PIX_FMT_YUVJ420P)
        return 0;

    av_frame_unref(r->converted);
    r->converted->format = dst_fmt;
    r->converted->width = input->width;
    r->converted->height = input->height;

    r->sws = sws_getCachedContext(r->sws, input->width, input->height,
                                  (enum AVPixelFormat)input->format,
                                  input->width, input->height, dst_fmt,
                                  SWS_BILINEAR, NULL, NULL, NULL);
    if (!r->sws)
        return -1;
    if (av_frame_get_buffer(r->converted, 32) < 0)
        return -1;
    if (av_frame_make_writable(r->converted) < 0)
        return -1;

    int rows = sws_scale(r->sws,
                         (const uint8_t * const *)input->data,
                         input->linesize, 0, input->height,
                         r->converted->data, r->converted->linesize);
    if (rows != input->height)
        return -1;
    av_frame_copy_props(r->converted, input);
    return 0;
}

/* ------------------------------------------------------------------------- */
/* Transform and draw helpers.                                                */
/* ------------------------------------------------------------------------- */

static void identity3(float m[9])
{
    memset(m, 0, sizeof(float) * 9);
    m[0] = m[4] = m[8] = 1.f;
}

static void multiply3(float out[9], const float a[9], const float b[9])
{
    float t[9];
    for (int row = 0; row < 3; ++row)
        for (int col = 0; col < 3; ++col)
            t[col * 3 + row] =
                    a[0 * 3 + row] * b[col * 3 + 0] +
                    a[1 * 3 + row] * b[col * 3 + 1] +
                    a[2 * 3 + row] * b[col * 3 + 2];
    memcpy(out, t, sizeof(t));
}

static void make_transform(FLGLES2Renderer *r, float out[9],
                           int target_w, int target_h,
                           int video_w, int video_h,
                           int disp_w, int disp_h, int effects)
{
    double x = effects ? r->manual_rotation[0] * FL_PI / 180.0 : 0.0;
    double y = effects ? r->manual_rotation[1] * FL_PI / 180.0 : 0.0;
    double z = effects ? (r->manual_rotation[2] + r->rotate_degrees) * FL_PI / 180.0 : 0.0;
    double vw = disp_w > 0 ? disp_w : video_w;
    double vh = disp_h > 0 ? disp_h : video_h;
    double sar = (r->sar_num > 0 && r->sar_den > 0)
                 ? (double)r->sar_num / r->sar_den : 1.0;
    double sw, sh, rw, rh, k, kx, ky;
    double sx = sin(x), cx = cos(x), sy = sin(y), cy = cos(y);
    double sz = sin(z), cz = cos(z);

    identity3(out);
    if (video_w <= 0 || video_h <= 0 || target_w <= 0 || target_h <= 0)
        return;

    vw *= sar;
    sw = vw;
    sh = vh;
    rw = fabs(cz) * sw + fabs(sz) * sh;
    rh = fabs(sz) * sw + fabs(cz) * sh;

    if (!effects) {
        kx = 1.0 / fmax(rw, 1.0);
        ky = 1.0 / fmax(rh, 1.0);
    } else if (r->scaling_mode == FL_SCALING_MODE_FILL) {
        kx = 1.0 / fmax(rw, 1.0);
        ky = 1.0 / fmax(rh, 1.0);
    } else {
        double kx_fit = target_w / fmax(rw, 1.0);
        double ky_fit = target_h / fmax(rh, 1.0);
        k = (r->scaling_mode == FL_SCALING_MODE_ASPECT_FILL)
            ? fmax(kx_fit, ky_fit) : fmin(kx_fit, ky_fit);
        kx = k / target_w;
        ky = k / target_h;
    }

    /* Column-major Rz * Ry * Rx, scaled into normalized device coordinates. */
    out[0] = (float)(cz * cy * sw * kx);
    out[1] = (float)(sz * cy * sw * ky);
    out[2] = 0.f;
    out[3] = (float)((cz * sy * sx - sz * cx) * sh * kx);
    out[4] = (float)((sz * sy * sx + cz * cx) * sh * ky);
    out[5] = 0.f;
    out[6] = 0.f;
    out[7] = 0.f;
    out[8] = 1.f;
}

static void bind_quad(GLuint program, const float transform[9])
{
    GLint loc;
    glUseProgram(program);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(GLfloat),
                          quad_vertices);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(GLfloat),
                          quad_vertices + 2);
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    loc = glGetUniformLocation(program, "uTransform");
    if (loc >= 0)
        glUniformMatrix3fv(loc, 1, GL_FALSE, transform);
}

static void draw_rgba(FLGLES2Renderer *r, GLuint texture,
                      const float transform[9], int flip)
{
    float m[9];
    GLint loc;
    memcpy(m, transform, sizeof(m));
    if (flip) {
        /* Flip texture coordinates without changing geometry. */
        static const GLfloat flipped[] = {
                -1.f,-1.f,0.f,1.f, 1.f,-1.f,1.f,1.f,
                -1.f,1.f,0.f,0.f, 1.f,1.f,1.f,0.f
        };
        glUseProgram(r->rgba_program);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4*sizeof(GLfloat), flipped);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4*sizeof(GLfloat), flipped+2);
        glEnableVertexAttribArray(0);
        glEnableVertexAttribArray(1);
        loc = glGetUniformLocation(r->rgba_program, "uTransform");
        if (loc >= 0) glUniformMatrix3fv(loc, 1, GL_FALSE, m);
    } else {
        bind_quad(r->rgba_program, m);
    }
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture);
    loc = glGetUniformLocation(r->rgba_program, "uImage");
    if (loc >= 0) glUniform1i(loc, 0);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

static void draw_background(FLGLES2Renderer *r)
{
    float m[9];
    identity3(m);
    glClearColor(r->background_color[0], r->background_color[1],
                 r->background_color[2], 1.f);
    glClear(GL_COLOR_BUFFER_BIT);
    if (r->background_texture)
        draw_rgba(r, r->background_texture, m, 1);
}

static int upload_video(FLGLES2Renderer *r, const AVFrame *frame)
{
    const AVFrame *f = frame;
    int w = frame->width, h = frame->height;
    int cw = (w + 1) / 2, ch = (h + 1) / 2;
    int nv12 = frame->format == AV_PIX_FMT_NV12;

    if (!valid_dimensions(w, h))
        return -1;

    if (frame->format != AV_PIX_FMT_YUV420P &&
        frame->format != AV_PIX_FMT_YUVJ420P &&
        frame->format != AV_PIX_FMT_NV12) {
        if (ensure_converted_frame(r, frame) < 0)
            return -1;
        f = r->converted;
        nv12 = 0;
    }

    int reallocate = !r->have_frame || r->video_width != w ||
                     r->video_height != h ||
                     r->video_format != (enum AVPixelFormat)f->format;

    if (upload_plane(r, r->plane[0], GL_LUMINANCE, w, h, reallocate,
                     f->data[0], f->linesize[0], 1) < 0)
        return -1;

    if (nv12) {
        if (upload_plane(r, r->plane[1], GL_LUMINANCE_ALPHA, cw, ch, reallocate,
                         f->data[1], f->linesize[1], 2) < 0)
            return -1;
    } else {
        if (upload_plane(r, r->plane[1], GL_LUMINANCE, cw, ch, reallocate,
                         f->data[1], f->linesize[1], 1) < 0 ||
            upload_plane(r, r->plane[2], GL_LUMINANCE, cw, ch, reallocate,
                         f->data[2], f->linesize[2], 1) < 0)
            return -1;
    }

    r->video_width = w;
    r->video_height = h;
    r->video_format = (enum AVPixelFormat)f->format;
    r->have_frame = 1;
    set_color_metadata(r, f);

    LOGI("[GLES2] upload_video success: "
         "format=%d size=%dx%d Y=%u U=%u V=%u",
         frame->format, w, h,
         r->plane[0], r->plane[1], r->plane[2]);

    return nv12 ? 1 : 0;
}

static void draw_video(FLGLES2Renderer *r, int nv12, const float transform[9], int effects)
{
    GLint loc;
    bind_quad(r->video_program, transform);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, r->plane[0]);
    loc = glGetUniformLocation(r->video_program, "uY");
    if (loc >= 0) glUniform1i(loc, 0);

    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, r->plane[1]);
    loc = glGetUniformLocation(r->video_program, "uU");
    if (loc >= 0) glUniform1i(loc, 1);
    loc = glGetUniformLocation(r->video_program, "uUV");
    if (loc >= 0) glUniform1i(loc, 1);

    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, r->plane[2]);
    loc = glGetUniformLocation(r->video_program, "uV");
    if (loc >= 0) glUniform1i(loc, 2);

    loc = glGetUniformLocation(r->video_program, "uNV12");
    if (loc >= 0) glUniform1i(loc, nv12);
    loc = glGetUniformLocation(r->video_program, "uHDR");
    if (loc >= 0) glUniform1i(loc, r->hdr_content);
    loc = glGetUniformLocation(r->video_program, "uTransfer");
    if (loc >= 0) glUniform1i(loc, r->hdr_transfer);
    loc = glGetUniformLocation(r->video_program, "uColorMatrix");
    if (loc >= 0) glUniformMatrix3fv(loc, 1, GL_FALSE, r->yuv_matrix);
    loc = glGetUniformLocation(r->video_program, "uColorOffset");
    if (loc >= 0) glUniform3fv(loc, 1, r->yuv_offset);
    loc = glGetUniformLocation(r->video_program, "uColorScale");
    if (loc >= 0) glUniform3fv(loc, 1, r->yuv_scale);
    loc = glGetUniformLocation(r->video_program, "uAdjust");
    if (loc >= 0)
        glUniform3f(loc, effects ? r->brightness : 1.f, effects ? r->saturation : 1.f, effects ? r->contrast : 1.f);

    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

    GLenum error = glGetError();

    if (error != GL_NO_ERROR) {
        LOGE("[GLES2] draw_video error=0x%x", error);
    }
}

/* ------------------------------------------------------------------------- */
/* SDL_GPU textures and FBOs.                                                 */
/* ------------------------------------------------------------------------- */

static void texture_dealloc(SDL_TextureOverlay *overlay)
{
    FLGLES2Texture *t = overlay ? (FLGLES2Texture *)overlay->opaque : NULL;
    FLGLES2Renderer *r;
    if (!t)
        return;
    r = t->renderer;
    if (renderer_enter(r)) {
        if (t->texture)
            glDeleteTextures(1, &t->texture);
        renderer_leave(r);
    }
    free(t->indices);
    free(t);
    overlay->opaque = NULL;
    renderer_unref(r);
}

static void *texture_get(SDL_TextureOverlay *overlay)
{
    return overlay ? overlay->opaque : NULL;
}

static int texture_upload_region(SDL_TextureOverlay *overlay, SDL_Rectangle rect,
                                 const void *pixels)
{
    FLGLES2Texture *t = overlay ? (FLGLES2Texture *)overlay->opaque : NULL;
    FLGLES2Renderer *r;
    int bpp;
    ptrdiff_t stride;
    uint8_t *rgba;
    size_t row_bytes;

    if (!t || !pixels || rect.x < 0 || rect.y < 0 || rect.w <= 0 ||
        rect.h <= 0 || rect.x > overlay->w - rect.w ||
        rect.y > overlay->h - rect.h)
        return -1;

    r = t->renderer;
    bpp = overlay->fmt == SDL_TEXTURE_FMT_A8 ? 1 : 4;
    stride = rect.stride ? rect.stride : rect.w * bpp;
    row_bytes = (size_t)rect.w * bpp;
    if (stride == INT_MIN || (size_t)abs((int)stride) < row_bytes)
        return -1;

    if (overlay->fmt == SDL_TEXTURE_FMT_A8) {
        for (int y = 0; y < rect.h; ++y) {
            const uint8_t *src = (const uint8_t *)pixels + (ptrdiff_t)y * stride;
            memcpy(t->indices + (size_t)(rect.y + y) * overlay->w + rect.x,
                   src, rect.w);
        }
        overlay->dirtyRect = SDL_union_rectangle(overlay->dirtyRect, rect);
        overlay->changed = 1;
        return 0;
    }

    rgba = (uint8_t *)malloc((size_t)rect.w * rect.h * 4);
    if (!rgba)
        return -1;
    for (int y = 0; y < rect.h; ++y) {
        const uint8_t *src = (const uint8_t *)pixels + (ptrdiff_t)y * stride;
        uint8_t *dst = rgba + (size_t)y * rect.w * 4;
        for (int x = 0; x < rect.w; ++x) {
            /* SDL_TEXTURE_FMT_BRGA is the legacy public spelling. */
            dst[x * 4 + 0] = src[x * 4 + 2];
            dst[x * 4 + 1] = src[x * 4 + 1];
            dst[x * 4 + 2] = src[x * 4 + 0];
            dst[x * 4 + 3] = src[x * 4 + 3];
        }
    }

    if (!renderer_enter(r)) {
        free(rgba);
        return -1;
    }
    glBindTexture(GL_TEXTURE_2D, t->texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexSubImage2D(GL_TEXTURE_2D, 0, rect.x, rect.y, rect.w, rect.h,
                    GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    int result = glGetError() == GL_NO_ERROR ? 0 : -1;
    renderer_leave(r);
    free(rgba);
    if (!result) {
        overlay->dirtyRect = SDL_union_rectangle(overlay->dirtyRect, rect);
        overlay->changed = 1;
    }
    return result;
}

static void texture_replace(SDL_TextureOverlay *overlay, SDL_Rectangle rect,
                            void *pixels)
{
    (void)texture_upload_region(overlay, rect, pixels);
}

static void texture_clear_dirty(SDL_TextureOverlay *overlay)
{
    FLGLES2Texture *t = overlay ? (FLGLES2Texture *)overlay->opaque : NULL;
    if (!t)
        return;
    if (overlay->fmt == SDL_TEXTURE_FMT_A8 && t->indices) {
        SDL_Rectangle q = overlay->dirtyRect;
        if (q.x >= 0 && q.y >= 0 && q.w > 0 && q.h > 0 &&
            q.x <= overlay->w - q.w && q.y <= overlay->h - q.h) {
            for (int y = 0; y < q.h; ++y)
                memset(t->indices + (size_t)(q.y + y) * overlay->w + q.x,
                       0, q.w);
        }
    } else if (t->renderer && renderer_enter(t->renderer)) {
        SDL_Rectangle q = overlay->dirtyRect;
        if (q.w > 0 && q.h > 0) {
            uint8_t *zero = (uint8_t *)calloc((size_t)q.w * q.h, 4);
            if (zero) {
                glBindTexture(GL_TEXTURE_2D, t->texture);
                glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
                glTexSubImage2D(GL_TEXTURE_2D, 0, q.x, q.y, q.w, q.h,
                                GL_RGBA, GL_UNSIGNED_BYTE, zero);
                free(zero);
            }
        }
        renderer_leave(t->renderer);
    }
    overlay->dirtyRect = (SDL_Rectangle){0};
    overlay->changed = 0;
}

static SDL_TextureOverlay *create_texture(FLGLES2Renderer *r, int w, int h,
                                          SDL_TEXTURE_FMT fmt,
                                          const void *pixels)
{
    SDL_TextureOverlay *overlay = NULL;
    FLGLES2Texture *t = NULL;
    if (!valid_dimensions(w, h) ||
        (fmt != SDL_TEXTURE_FMT_BRGA && fmt != SDL_TEXTURE_FMT_A8))
        return NULL;

    overlay = (SDL_TextureOverlay *)calloc(1, sizeof(*overlay));
    t = (FLGLES2Texture *)calloc(1, sizeof(*t));
    if (!overlay || !t)
        goto fail;

    t->renderer = r;
    if (fmt == SDL_TEXTURE_FMT_A8) {
        t->indices = (uint8_t *)calloc((size_t)w, h);
        if (!t->indices)
            goto fail;
    }
    if (!renderer_enter(r))
        goto fail;
    t->texture = create_gl_texture(GL_RGBA, w, h, GL_LINEAR, NULL);
    renderer_leave(r);
    if (!t->texture)
        goto fail;

    renderer_ref(r);
    overlay->opaque = t;
    overlay->w = w;
    overlay->h = h;
    overlay->fmt = fmt;
    overlay->scale = 1.f;
    overlay->refCount = 1;
    overlay->getTexture = texture_get;
    overlay->replaceRegion = texture_replace;
    overlay->clearDirtyRect = texture_clear_dirty;
    overlay->dealloc = texture_dealloc;

    if (pixels) {
        SDL_Rectangle q = {0, 0, w, h, w * (fmt == SDL_TEXTURE_FMT_A8 ? 1 : 4)};
        if (texture_upload_region(overlay, q, pixels)) {
            SDL_TextureOverlay_Release(&overlay);
            return NULL;
        }
    }
    return overlay;

    fail:
    if (t) {
        free(t->indices);
        free(t);
    }
    free(overlay);
    return NULL;
}

static void expand_palette(SDL_TextureOverlay *overlay)
{
    FLGLES2Texture *t = (FLGLES2Texture *)overlay->opaque;
    uint8_t *rgba;
    if (!t || !t->indices)
        return;
    rgba = (uint8_t *)malloc((size_t)overlay->w * overlay->h * 4);
    if (!rgba)
        return;
    for (size_t i = 0, n = (size_t)overlay->w * overlay->h; i < n; ++i) {
        uint32_t c = overlay->palette[t->indices[i]];
        unsigned a = c >> 24;
        rgba[i * 4 + 0] = (uint8_t)((((c >> 16) & 255) * a + 127) / 255);
        rgba[i * 4 + 1] = (uint8_t)((((c >> 8) & 255) * a + 127) / 255);
        rgba[i * 4 + 2] = (uint8_t)(((c & 255) * a + 127) / 255);
        rgba[i * 4 + 3] = (uint8_t)a;
    }
    glBindTexture(GL_TEXTURE_2D, t->texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, overlay->w, overlay->h,
                    GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    free(rgba);
}

static void fbo_clear(SDL_FBOOverlay *overlay)
{
    FLGLES2FBO *f = overlay ? (FLGLES2FBO *)overlay->opaque : NULL;
    if (!f || !renderer_enter(f->renderer))
        return;
    glBindFramebuffer(GL_FRAMEBUFFER, f->framebuffer);
    glViewport(0, 0, overlay->w, overlay->h);
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    renderer_leave(f->renderer);
}

static void fbo_begin(SDL_GPU *gpu, SDL_FBOOverlay *overlay, int ass)
{
    FLGLES2FBO *f = overlay ? (FLGLES2FBO *)overlay->opaque : NULL;
    (void)gpu;
    (void)ass;
    if (!f || !renderer_enter(f->renderer))
        return;
    glBindFramebuffer(GL_FRAMEBUFFER, f->framebuffer);
    glViewport(0, 0, overlay->w, overlay->h);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    f->drawing = 1;
}

static void fbo_draw_texture(SDL_GPU *gpu, SDL_FBOOverlay *fo,
                             SDL_TextureOverlay *to, SDL_Rectangle frame)
{
    FLGLES2FBO *f = fo ? (FLGLES2FBO *)fo->opaque : NULL;
    FLGLES2Texture *t = to ? (FLGLES2Texture *)to->opaque : NULL;
    float m[9];
    (void)gpu;
    if (!f || !t || !f->drawing)
        return;
    if (to->fmt == SDL_TEXTURE_FMT_A8)
        expand_palette(to);
    identity3(m);
    /* Pixel-space destination rectangle -> clip-space transform. */
    float x0 = (2.f * frame.x / fo->w) - 1.f;
    float x1 = (2.f * (frame.x + frame.w) / fo->w) - 1.f;
    float y0 = 1.f - (2.f * frame.y / fo->h);
    float y1 = 1.f - (2.f * (frame.y + frame.h) / fo->h);
    m[0] = (x1 - x0) * 0.5f;
    m[4] = (y0 - y1) * 0.5f;
    m[6] = (x1 + x0) * 0.5f;
    m[7] = (y0 + y1) * 0.5f;

    bind_quad(f->renderer->rgba_program, m);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, t->texture);
    GLint loc = glGetUniformLocation(f->renderer->rgba_program, "uImage");
    if (loc >= 0) glUniform1i(loc, 0);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

static void fbo_end(SDL_GPU *gpu, SDL_FBOOverlay *overlay)
{
    FLGLES2FBO *f = overlay ? (FLGLES2FBO *)overlay->opaque : NULL;
    (void)gpu;
    if (!f || !f->drawing)
        return;
    glDisable(GL_BLEND);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    f->drawing = 0;
    renderer_leave(f->renderer);
}

static SDL_TextureOverlay *fbo_get_texture(SDL_FBOOverlay *overlay)
{
    FLGLES2FBO *f = overlay ? (FLGLES2FBO *)overlay->opaque : NULL;
    return f ? SDL_TextureOverlay_Retain(f->texture) : NULL;
}

static void fbo_dealloc(SDL_FBOOverlay *overlay)
{
    FLGLES2FBO *f = overlay ? (FLGLES2FBO *)overlay->opaque : NULL;
    if (!f)
        return;
    if (renderer_enter(f->renderer)) {
        if (f->framebuffer)
            glDeleteFramebuffers(1, &f->framebuffer);
        renderer_leave(f->renderer);
    }
    SDL_TextureOverlay_Release(&f->texture);
    renderer_unref(f->renderer);
    free(f);
    overlay->opaque = NULL;
    free(overlay);
}

static SDL_FBOOverlay *create_fbo(FLGLES2Renderer *r, int w, int h)
{
    SDL_FBOOverlay *overlay = NULL;
    FLGLES2FBO *f = NULL;
    FLGLES2Texture *t;
    if (!valid_dimensions(w, h))
        return NULL;

    overlay = (SDL_FBOOverlay *)calloc(1, sizeof(*overlay));
    f = (FLGLES2FBO *)calloc(1, sizeof(*f));
    if (!overlay || !f)
        goto fail;

    f->renderer = r;
    f->texture = create_texture(r, w, h, SDL_TEXTURE_FMT_BRGA, NULL);
    if (!f->texture)
        goto fail;
    t = (FLGLES2Texture *)f->texture->opaque;

    if (!renderer_enter(r))
        goto fail;
    glGenFramebuffers(1, &f->framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, f->framebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                           GL_TEXTURE_2D, t->texture, 0);
    GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    renderer_leave(r);
    if (status != GL_FRAMEBUFFER_COMPLETE)
        goto fail;

    renderer_ref(r);
    overlay->opaque = f;
    overlay->w = w;
    overlay->h = h;
    overlay->clear = fbo_clear;
    overlay->beginDraw = fbo_begin;
    overlay->drawTexture = fbo_draw_texture;
    overlay->endDraw = fbo_end;
    overlay->getTexture = fbo_get_texture;
    overlay->dealloc = fbo_dealloc;
    return overlay;

    fail:
    if (f) {
        if (f->texture)
            SDL_TextureOverlay_Release(&f->texture);
        free(f);
    }
    free(overlay);
    return NULL;
}

static SDL_TextureOverlay *gpu_create_texture(SDL_GPU *gpu, int w, int h,
                                              SDL_TEXTURE_FMT fmt,
                                              const void *pixels)
{
    FLGLES2Renderer *r = gpu ? (FLGLES2Renderer *)gpu->opaque : NULL;
    SDL_TextureOverlay *result;
    if (!r || !renderer_enter(r))
        return NULL;
    result = create_texture(r, w, h, fmt, pixels);
    renderer_leave(r);
    return result;
}

static SDL_FBOOverlay *gpu_create_fbo(SDL_GPU *gpu, int w, int h)
{
    FLGLES2Renderer *r = gpu ? (FLGLES2Renderer *)gpu->opaque : NULL;
    SDL_FBOOverlay *result;
    if (!r || !renderer_enter(r))
        return NULL;
    result = create_fbo(r, w, h);
    renderer_leave(r);
    return result;
}

static void gpu_dealloc(SDL_GPU *gpu)
{
    if (!gpu)
        return;
    /* The SDL_GPU shell is player-owned; this callback only detaches it. */
    FLGLES2Renderer *r = (FLGLES2Renderer *)gpu->opaque;
    if (r) {
        pthread_mutex_lock(&r->mutex);
        if (r->gpu == gpu)
            r->gpu = NULL;
        pthread_mutex_unlock(&r->mutex);
    }
    gpu->opaque = NULL;
    free(gpu);
}

/* ------------------------------------------------------------------------- */
/* Background image and separable blur.                                       */
/* ------------------------------------------------------------------------- */

static int rebuild_background_texture(FLGLES2Renderer *r)
{
    if (!r->background_pixels || r->background_width <= 0 ||
        r->background_height <= 0)
        return 0;

    if (r->background_src_texture)
        glDeleteTextures(1, &r->background_src_texture);
    r->background_src_texture = create_gl_texture(
            GL_RGBA, r->background_width, r->background_height,
            GL_LINEAR, r->background_pixels);
    if (!r->background_src_texture)
        return -1;

    for (int i = 0; i < 2; ++i) {
        if (r->blur_texture[i])
            glDeleteTextures(1, &r->blur_texture[i]);
        if (r->blur_fbo[i])
            glDeleteFramebuffers(1, &r->blur_fbo[i]);
        r->blur_texture[i] = create_gl_texture(
                GL_RGBA, r->background_width, r->background_height,
                GL_LINEAR, NULL);
        glGenFramebuffers(1, &r->blur_fbo[i]);
        glBindFramebuffer(GL_FRAMEBUFFER, r->blur_fbo[i]);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                               GL_TEXTURE_2D, r->blur_texture[i], 0);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            return -1;
        }
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    r->background_dirty = 0;
    return 0;
}

static void blur_background(FLGLES2Renderer *r)
{
    if (!r->blur_program || !r->background_src_texture ||
        r->blur_iterations <= 0 || r->blur_sigma <= 0.f)
        return;

    GLuint source = r->background_src_texture;
    for (int n = 0; n < r->blur_iterations; ++n) {
        for (int axis = 0; axis < 2; ++axis) {
            int target = axis;
            glBindFramebuffer(GL_FRAMEBUFFER, r->blur_fbo[target]);
            glViewport(0, 0, r->background_width, r->background_height);
            bind_quad(r->blur_program, (const float[9]){
                    1,0,0, 0,1,0, 0,0,1
            });
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, source);
            GLint loc = glGetUniformLocation(r->blur_program, "uImage");
            if (loc >= 0) glUniform1i(loc, 0);
            loc = glGetUniformLocation(r->blur_program, "uStep");
            if (loc >= 0)
                glUniform2f(loc, axis == 0 ? 1.f/r->background_width : 0.f,
                            axis == 1 ? 1.f/r->background_height : 0.f);
            loc = glGetUniformLocation(r->blur_program, "uSigma");
            if (loc >= 0) glUniform1f(loc, r->blur_sigma);
            glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
            source = r->blur_texture[target];
        }
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    r->background_texture = source;
}

/* ------------------------------------------------------------------------- */
/* Subtitle composition and presentation.                                     */
/* ------------------------------------------------------------------------- */

static void draw_subtitle(FLGLES2Renderer *r, const float transform[9])
{
    FLGLES2Texture *t;
    if (!r->subtitle || !r->subtitle->opaque)
        return;
    t = (FLGLES2Texture *)r->subtitle->opaque;
    if (r->subtitle->fmt == SDL_TEXTURE_FMT_A8)
        expand_palette(r->subtitle);
    glEnable(GL_BLEND);
    /* Overlay pixels are premultiplied RGBA. */
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    draw_rgba(r, t->texture, transform, 1);
    glDisable(GL_BLEND);
}

static int render_scene_target(FLGLES2Renderer *r, GLuint fbo, int w, int h, int type);

static int present(FLGLES2Renderer *r, int disp_w, int disp_h)
{
    if (r->window_surface == EGL_NO_SURFACE) {
        LOGE("[GLES2] present failed: window_surface is NULL");
        return -1;
    }

    if (disp_w > 0 && disp_h > 0) {
        r->frame_disp_w = disp_w;
        r->frame_disp_h = disp_h;
    }

    EGLBoolean current = eglMakeCurrent(r->display, r->window_surface, r->window_surface, r->context);

    if (!current) {
        EGLint error = eglGetError();
        LOGE("[GLES2] window eglMakeCurrent failed: 0x%x", error);
        return -1;
    }

    if (render_scene_target(r, 0, r->display_width, r->display_height, FL_SNAPSHOT_TYPE_SCREEN) < 0) {
        eglMakeCurrent(r->display, r->pbuffer, r->pbuffer, r->context);
        return -1;
    }

    EGLBoolean swapped = eglSwapBuffers(r->display, r->window_surface);
    EGLint swap_error = swapped ? EGL_SUCCESS : eglGetError();

    if (!eglMakeCurrent(r->display, r->pbuffer, r->pbuffer, r->context)) {
        LOGE("[GLES2] restore pbuffer failed: 0x%x", eglGetError());
        return -1;
    }

    if (!swapped) {
        LOGE("[GLES2] eglSwapBuffers failed: 0x%x", swap_error);
        return -1;
    }

    return 0;
}

static void draw_external_video(FLGLES2Renderer *r, const float transform[9], int effects)
{
    GLint loc;
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, 0);
    bind_quad(r->oes_program, transform);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_EXTERNAL_OES, r->external_texture);
    loc = glGetUniformLocation(r->oes_program, "uImage");
    if (loc >= 0) glUniform1i(loc, 0);
    loc = glGetUniformLocation(r->oes_program, "uTexMatrix");
    if (loc >= 0) glUniformMatrix4fv(loc, 1, GL_FALSE, r->tex_matrix);
    loc = glGetUniformLocation(r->oes_program, "uAdjust");
    if (loc >= 0)
        glUniform3f(loc, effects ? r->brightness : 1.f,
                    effects ? r->saturation : 1.f,
                    effects ? r->contrast : 1.f);

    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glBindTexture(GL_TEXTURE_EXTERNAL_OES, 0);
}

static int render_scene_target(FLGLES2Renderer *r, GLuint fbo, int w, int h, int type)
{
    GLenum error;
    float transform[9];
    int screen = (type == FL_SNAPSHOT_TYPE_SCREEN);
    int effects = screen || (type == FL_SNAPSHOT_TYPE_EFFECT_SUBTITLE_ORIGIN);

    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, w, h);

    glClearColor(r->background_color[0], r->background_color[1], r->background_color[2], 1.f);
    glClear(GL_COLOR_BUFFER_BIT);
    if (screen && r->background_texture && (!r->have_frame || r->scaling_mode == FL_SCALING_MODE_ASPECT_FIT)) {
        float bg_m[9];
        identity3(bg_m);
        draw_rgba(r, r->background_texture, bg_m, 1);
    }

    make_transform(r, transform, w, h, r->video_width, r->video_height, r->frame_disp_w, r->frame_disp_h, effects);

    if (r->have_frame && r->video_format == AV_PIX_FMT_MEDIACODEC && r->oes_program)
        draw_external_video(r, transform, effects);
    else if (r->have_frame)
        draw_video(r, r->video_format == AV_PIX_FMT_NV12, transform, effects);

    if (type != FL_SNAPSHOT_TYPE_ORIGIN)
        draw_subtitle(r, transform);

    error = glGetError();
    if (error != GL_NO_ERROR) {
        LOGE("[GLES2] render_scene GL error=0x%x", error);
        return -1;
    }
    return 0;
}

static int render_scene(FLGLES2Renderer *r, int present_frame, int disp_w, int disp_h)
{

    if (present_frame)
        return present(r, disp_w, disp_h);

    if (disp_w > 0 && disp_h > 0) {
        r->frame_disp_w = disp_w;
        r->frame_disp_h = disp_h;
    }

    if (render_scene_target(r, 0, r->display_width, r->display_height, FL_SNAPSHOT_TYPE_SCREEN) < 0)
        return -1;

    return 0;
}

/* ------------------------------------------------------------------------- */
/* Public renderer API.                                                       */
/* ------------------------------------------------------------------------- */

FLGLES2Renderer *fl_gles2_renderer_create(void)
{
    FLGLES2Renderer *r = (FLGLES2Renderer *)calloc(1, sizeof(*r));
    if (!r)
        return NULL;

    pthread_mutexattr_t attr;
    pthread_mutexattr_init(&attr);
    pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
    pthread_mutex_init(&r->mutex, &attr);
    pthread_mutexattr_destroy(&attr);

    r->refs = 1;
    r->display = EGL_NO_DISPLAY;
    r->context = EGL_NO_CONTEXT;
    r->pbuffer = EGL_NO_SURFACE;
    r->window_surface = EGL_NO_SURFACE;
    r->brightness = 1.f;
    r->saturation = 1.f;
    r->contrast = 1.f;
    r->background_color[0] = 0.f;
    r->background_color[1] = 0.f;
    r->background_color[2] = 0.f;
    r->sar_num = r->sar_den = 1;
    r->scaling_mode = FL_SCALING_MODE_ASPECT_FIT;
    r->blur_iterations = 3;
    r->blur_sigma = 30.f;
    r->allow_hdr_display = 0;
    r->yuv_matrix[0] = r->yuv_matrix[4] = r->yuv_matrix[8] = 1.f;
    r->yuv_scale[0] = r->yuv_scale[1] = r->yuv_scale[2] = 1.f;

    if (init_egl(r) < 0) {
        fl_gles2_renderer_destroy(r);
        return NULL;
    }
    return r;
}

void fl_gles2_renderer_destroy(FLGLES2Renderer *r)
{
    if (!r)
        return;

    pthread_mutex_lock(&r->mutex);
    if (r->dead) {
        pthread_mutex_unlock(&r->mutex);
        return;
    }
    /* Mark dead only after acquiring the lock. Cleanup uses the live context. */
    LOGI("[GLES2] renderer totals: oes_frames=%lu cpu_uploads=%lu", r->oes_frames, r->cpu_uploads);
    av_frame_free(&r->mc_last);
    mc2_cleanup(r);
    if (r->context != EGL_NO_CONTEXT &&
        eglMakeCurrent(r->display, r->pbuffer, r->pbuffer, r->context)) {
        if (r->video_program) glDeleteProgram(r->video_program);
        if (r->rgba_program) glDeleteProgram(r->rgba_program);
        if (r->blur_program) glDeleteProgram(r->blur_program);
        if (r->oes_program) glDeleteProgram(r->oes_program);
        if (r->vertex_buffer) glDeleteBuffers(1, &r->vertex_buffer);
        glDeleteTextures(3, r->plane);
        if (r->external_texture) glDeleteTextures(1, &r->external_texture);
        if (r->background_src_texture) glDeleteTextures(1, &r->background_src_texture);
        glDeleteTextures(2, r->blur_texture);
        glDeleteFramebuffers(2, r->blur_fbo);
        eglMakeCurrent(r->display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    }
    if (r->window_surface != EGL_NO_SURFACE)
        eglDestroySurface(r->display, r->window_surface);
    if (r->pbuffer != EGL_NO_SURFACE)
        eglDestroySurface(r->display, r->pbuffer);
    if (r->context != EGL_NO_CONTEXT)
        eglDestroyContext(r->display, r->context);
    if (r->display != EGL_NO_DISPLAY)
        eglTerminate(r->display);

    r->dead = 1;
    r->window_surface = EGL_NO_SURFACE;
    r->pbuffer = EGL_NO_SURFACE;
    r->context = EGL_NO_CONTEXT;
    if (r->window) {
        ANativeWindow_release(r->window);
        r->window = NULL;
    }
    if (r->sws) sws_freeContext(r->sws);
    if (r->converted) av_frame_free(&r->converted);
    free(r->pack_buf);
    r->pack_buf = NULL;
    free(r->background_pixels);
    r->background_pixels = NULL;
    SDL_TextureOverlay_Release(&r->subtitle);
    SDL_GPU *gpu = r->gpu;
    r->gpu = NULL;
    if (gpu) {
        gpu->opaque = NULL;
        /* Shell is owned by the player after get_gpu(). */
        if (!r->gpu_exported)
            free(gpu);
    }
    pthread_mutex_unlock(&r->mutex);
    renderer_unref(r);
}

int fl_gles2_renderer_set_surface(FLGLES2Renderer *r,
                                  ANativeWindow *window)
{
    EGLSurface surface = EGL_NO_SURFACE;
    EGLSurface old_surface;
    EGLint w = 0;
    EGLint h = 0;

    if (!r || !renderer_enter(r))
        return -1;

    if (!window) {
        old_surface = r->window_surface;
        if (old_surface != EGL_NO_SURFACE) {
            eglMakeCurrent(r->display, r->pbuffer, r->pbuffer, r->context);
            eglDestroySurface(r->display, old_surface);
            r->window_surface = EGL_NO_SURFACE;
        }
        if (r->window) {
            ANativeWindow_release(r->window);
            r->window = NULL;
        }
        r->display_width = 0;
        r->display_height = 0;
        renderer_leave(r);
        return 0;
    }

    surface = eglCreateWindowSurface(r->display, r->config, (EGLNativeWindowType)window, NULL);

    if (surface == EGL_NO_SURFACE) {
        EGLint error = eglGetError();

        LOGE("[GLES2] eglCreateWindowSurface failed: 0x%x", error);

        renderer_leave(r);
        return -1;
    }

    if (!eglQuerySurface(r->display, surface, EGL_WIDTH, &w) ||
        !eglQuerySurface(r->display, surface, EGL_HEIGHT, &h)) {

        EGLint error = eglGetError();

        LOGE("[GLES2] eglQuerySurface failed: 0x%x", error);

        eglDestroySurface(r->display, surface);

        renderer_leave(r);
        return -1;
    }

    if (w <= 0 || h <= 0) {
        LOGE("[GLES2] invalid surface size: %dx%d", w, h);

        eglDestroySurface(r->display, surface);

        renderer_leave(r);
        return -1;
    }

    old_surface = r->window_surface;

    if (old_surface != EGL_NO_SURFACE) {

        if (!eglMakeCurrent(r->display, r->pbuffer,
                            r->pbuffer, r->context)) {

            EGLint error = eglGetError();

            LOGE("[GLES2] switch to pbuffer before destroy "
                 "old surface failed: 0x%x", error);

            eglDestroySurface(r->display, surface);

            renderer_leave(r);
            return -1;
        }

        if (!eglDestroySurface(r->display, old_surface)) {

            EGLint error = eglGetError();

            LOGE("[GLES2] destroy old window surface failed: 0x%x",
                 error);

            eglDestroySurface(r->display, surface);

            renderer_leave(r);
            return -1;
        }
    }

    r->window_surface = surface;

    r->display_width = w;
    r->display_height = h;

    ANativeWindow_acquire(window);

    if (r->window)
        ANativeWindow_release(r->window);

    r->window = window;

    LOGI("[GLES2] set_surface success: "
         "surface=%p size=%dx%d window=%p",
         surface, w, h, window);

    renderer_leave(r);

    return 0;
}

int fl_gles2_renderer_display(FLGLES2Renderer *r, const AVFrame *frame,
                              int disp_w, int disp_h, int rotate_degrees,
                              int sar_num, int sar_den)
{
    int nv12;
    int result;

    if (!r || !frame || !renderer_enter(r))
        return -1;

    if (disp_w <= 0 || disp_h <= 0 ||
        r->window_surface == EGL_NO_SURFACE) {
        LOGE("[GLES2] display invalid: "
             "size=%dx%d window_surface=%p",
             disp_w, disp_h, r->window_surface);

        renderer_leave(r);
        return -1;
    }

    EGLint surf_w = 0, surf_h = 0;
    if (eglQuerySurface(r->display, r->window_surface, EGL_WIDTH, &surf_w) &&
        eglQuerySurface(r->display, r->window_surface, EGL_HEIGHT, &surf_h) &&
        surf_w > 0 && surf_h > 0) {
        r->display_width = surf_w;
        r->display_height = surf_h;
    }
    r->rotate_degrees = rotate_degrees;
    r->sar_num = sar_num > 0 ? sar_num : 1;
    r->sar_den = sar_den > 0 ? sar_den : 1;

    if (frame->format == AV_PIX_FMT_MEDIACODEC) {
        LOGI("[GLES2] display received MEDIACODEC frame: %dx%d data[3]=%p",
             frame->width, frame->height, frame->data[3]);
        if (mc2_upload(r, frame) < 0) {
            renderer_leave(r);
            return -1;
        }
        r->hdr_content = 0;
        r->hdr_transfer = 0;
        r->hdr_display_active = 0;
        nv12 = 0;
    } else {
        nv12 = upload_video(r, frame);
    }

    if (nv12 < 0) {
        LOGE("[GLES2] upload_video failed: format=%d size=%dx%d",
             frame->format, frame->width, frame->height);

        renderer_leave(r);
        return -1;
    }

    result = render_scene(r, 1, disp_w, disp_h);

    if (result < 0) {
        LOGE("[GLES2] render_scene failed");
        renderer_leave(r);
        return -1;
    }

    r->last_frame_valid = 1;

    renderer_leave(r);
    return 0;
}

int fl_gles2_renderer_display_sub_overlay(FLGLES2Renderer *r)
{
    int result;
    if (!r || !renderer_enter(r))
        return -1;
    if (!r->last_frame_valid) {
        renderer_leave(r);
        return 0;
    }
    result = render_scene(r, 1, 0, 0);
    renderer_leave(r);
    return result;
}

void fl_gles2_renderer_set_sub_overlay(FLGLES2Renderer *r,
                                       SDL_TextureOverlay *overlay)
{
    SDL_TextureOverlay *retained = overlay ? SDL_TextureOverlay_Retain(overlay) : NULL;
    if (!r)
        return;
    pthread_mutex_lock(&r->mutex);
    SDL_TextureOverlay *old = r->subtitle;
    r->subtitle = retained;
    pthread_mutex_unlock(&r->mutex);
    SDL_TextureOverlay_Release(&old);
}

SDL_TextureOverlay *fl_gles2_renderer_get_sub_overlay(FLGLES2Renderer *r)
{
    SDL_TextureOverlay *overlay;
    if (!r)
        return NULL;
    pthread_mutex_lock(&r->mutex);
    overlay = r->subtitle ? SDL_TextureOverlay_Retain(r->subtitle) : NULL;
    pthread_mutex_unlock(&r->mutex);
    return overlay;
}

SDL_GPU *fl_gles2_renderer_get_gpu(FLGLES2Renderer *r)
{
    if (!r)
        return NULL;
    pthread_mutex_lock(&r->mutex);
    if (!r->gpu && !r->dead) {
        r->gpu = (SDL_GPU *)calloc(1, sizeof(*r->gpu));
        if (r->gpu) {
            r->gpu->opaque = r;
            r->gpu->createTexture = gpu_create_texture;
            r->gpu->createFBO = gpu_create_fbo;
            r->gpu->dealloc = gpu_dealloc;
        }
    }
    if (r->gpu)
        r->gpu_exported = 1;
    SDL_GPU *gpu = r->gpu;
    pthread_mutex_unlock(&r->mutex);
    return gpu;
}

void fl_gles2_renderer_detach_gpu(FLGLES2Renderer *r)
{
    if (!r)
        return;
    pthread_mutex_lock(&r->mutex);
    if (r->gpu) {
        r->gpu->opaque = NULL;
        r->gpu = NULL;
    }
    r->gpu_exported = 0;
    pthread_mutex_unlock(&r->mutex);
}

void fl_gles2_renderer_set_scaling_mode(FLGLES2Renderer *r, int mode)
{
    if (!r) return;
    if (mode < FL_SCALING_MODE_ASPECT_FIT || mode > FL_SCALING_MODE_FILL)
        return;
    pthread_mutex_lock(&r->mutex);
    r->scaling_mode = mode;
    pthread_mutex_unlock(&r->mutex);
}

int fl_gles2_renderer_get_scaling_mode(FLGLES2Renderer *r)
{
    int mode;
    if (!r) return FL_SCALING_MODE_ASPECT_FIT;
    pthread_mutex_lock(&r->mutex);
    mode = r->scaling_mode;
    pthread_mutex_unlock(&r->mutex);
    return mode;
}

void fl_gles2_renderer_set_rotate_degrees(FLGLES2Renderer *r,
                                          float x, float y, float z)
{
    if (!r) return;
    pthread_mutex_lock(&r->mutex);
    r->manual_rotation[0] = x;
    r->manual_rotation[1] = y;
    r->manual_rotation[2] = z;
    pthread_mutex_unlock(&r->mutex);
}

void fl_gles2_renderer_set_color_adjust(FLGLES2Renderer *r, float brightness,
                                        float saturation, float contrast)
{
    if (!r) return;
    pthread_mutex_lock(&r->mutex);
    r->brightness = fmaxf(0.f, fminf(brightness, 2.f));
    r->saturation = fmaxf(0.f, fminf(saturation, 2.f));
    r->contrast = fmaxf(0.f, fminf(contrast, 2.f));
    pthread_mutex_unlock(&r->mutex);
}

void fl_gles2_renderer_set_background_color(FLGLES2Renderer *r,
                                            int red, int green, int blue)
{
    if (!r) return;
    pthread_mutex_lock(&r->mutex);
    r->background_color[0] = fmaxf(0.f, fminf(red / 255.f, 1.f));
    r->background_color[1] = fmaxf(0.f, fminf(green / 255.f, 1.f));
    r->background_color[2] = fmaxf(0.f, fminf(blue / 255.f, 1.f));
    pthread_mutex_unlock(&r->mutex);
}

void fl_gles2_renderer_set_background_image(FLGLES2Renderer *r,
                                            const void *pixels,
                                            int width, int height)
{
    uint8_t *copy = NULL;
    if (!r) return;
    if (pixels && valid_dimensions(width, height)) {
        size_t bytes = (size_t)width * height * 4;
        copy = (uint8_t *)malloc(bytes);
        if (copy)
            memcpy(copy, pixels, bytes);
    }
    pthread_mutex_lock(&r->mutex);
    free(r->background_pixels);
    r->background_pixels = copy;
    r->background_width = copy ? width : 0;
    r->background_height = copy ? height : 0;
    r->background_dirty = 1;
    r->background_enabled = copy != NULL;
    pthread_mutex_unlock(&r->mutex);

    if (renderer_enter(r)) {
        if (!r->background_pixels) {
            if (r->background_src_texture) {
                glDeleteTextures(1, &r->background_src_texture);
                r->background_src_texture = 0;
            }
            r->background_texture = 0;
            r->background_dirty = 0;
        } else if (r->background_dirty && rebuild_background_texture(r) == 0) {
            blur_background(r);
        }
        renderer_leave(r);
    }
}

void fl_gles2_renderer_set_background_blur(FLGLES2Renderer *r,
                                           int iterations, float sigma)
{
    if (!r) return;
    pthread_mutex_lock(&r->mutex);
    r->blur_iterations = iterations < 0 ? 0 : (iterations > 8 ? 8 : iterations);
    r->blur_sigma = sigma < 0.f ? 0.f : (sigma > 24.f ? 24.f : sigma);
    r->background_dirty = 1;
    pthread_mutex_unlock(&r->mutex);
    if (renderer_enter(r)) {
        if (r->background_pixels && rebuild_background_texture(r) == 0)
            blur_background(r);
        renderer_leave(r);
    }
}

void fl_gles2_renderer_set_allow_hdr_display(FLGLES2Renderer *r, int allow)
{
    if (!r) return;
    pthread_mutex_lock(&r->mutex);
    /*
     * Unsupported in OpenGL ES 2.0:
     * ES 2.0 lacks 10-bit/half-float swapchain color formats (e.g. RGBA1010102 / RGBA16F)
     * and EGL HDR metadata extensions (EGL_EXT_surface_SMPTE2086_metadata).
     * HDR inputs are always tone-mapped to 8-bit SDR in video_shader_100.
     */
    r->allow_hdr_display = 0;
    r->hdr_display_active = 0;
    (void)allow;
    pthread_mutex_unlock(&r->mutex);
}

int fl_gles2_renderer_is_hdr_content(FLGLES2Renderer *r)
{
    int result;
    if (!r) return 0;
    pthread_mutex_lock(&r->mutex);
    result = r->hdr_content;
    pthread_mutex_unlock(&r->mutex);
    return result;
}

int fl_gles2_renderer_is_hdr_display_active(FLGLES2Renderer *r)
{
    /*
     * Unsupported in OpenGL ES 2.0:
     * Direct HDR pass-through requires ES 3.0+ and Wide-Color-Gamut/PQ EGL surfaces.
     */
    (void)r;
    return 0;
}

/* Snapshot: read the currently rendered output as tightly packed RGBA.
 * GLES2 backend supports origin/screen captures as the current scene; effect
 * snapshot types are rendered through the same effect-free SDR path. */
int fl_gles2_renderer_take_snapshot(FLGLES2Renderer *r, int type,
                                    int *out_w, int *out_h, void **out_pixels)
{
    uint8_t *pixels = NULL;
    uint8_t *tmp = NULL;
    GLuint tex = 0;
    GLuint fbo = 0;
    int w, h;
    int ret = -1;

    if (!r || !out_w || !out_h || !out_pixels ||
        type < FL_SNAPSHOT_TYPE_ORIGIN ||
        type > FL_SNAPSHOT_TYPE_EFFECT_SUBTITLE_ORIGIN)
        return -1;

    *out_pixels = NULL;
    *out_w = *out_h = 0;

    if (!renderer_enter(r))
        return -1;

    if (!r->have_frame)
        goto done;

    if (type == FL_SNAPSHOT_TYPE_SCREEN) {
        w = r->display_width;
        h = r->display_height;
    } else {
        w = r->video_width;
        h = r->video_height;
        if (type == FL_SNAPSHOT_TYPE_EFFECT_SUBTITLE_ORIGIN) {
            int deg = (int)fabsf(fmodf(r->manual_rotation[2] + (float)r->rotate_degrees, 360.f));
            if ((deg / 90) % 2 == 1) {
                int swap = w;
                w = h;
                h = swap;
            }
        }
    }

    if (!valid_dimensions(w, h))
        goto done;

    tex = create_gl_texture(GL_RGBA, w, h, GL_LINEAR, NULL);
    if (!tex)
        goto done;

    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                           GL_TEXTURE_2D, tex, 0);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        goto done;

    pixels = (uint8_t *)malloc((size_t)w * h * 4);
    tmp = (uint8_t *)malloc((size_t)w * 4);
    if (!pixels || !tmp)
        goto done;

    if (render_scene_target(r, fbo, w, h, type) < 0)
        goto done;

    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    if (glGetError() != GL_NO_ERROR)
        goto done;

    size_t stride = (size_t)w * 4;
    for (int y = 0; y < h / 2; ++y) {
        uint8_t *a = pixels + (size_t)y * stride;
        uint8_t *b = pixels + (size_t)(h - 1 - y) * stride;
        memcpy(tmp, a, stride);
        memcpy(a, b, stride);
        memcpy(b, tmp, stride);
    }

    *out_w = w;
    *out_h = h;
    *out_pixels = pixels;
    pixels = NULL;
    ret = 0;

done:
    free(tmp);
    free(pixels);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    if (fbo) glDeleteFramebuffers(1, &fbo);
    if (tex) glDeleteTextures(1, &tex);
    renderer_leave(r);
    return ret;
}

/* MediaCodec Surface/OES path is intentionally disabled in GLES2 build. */
int fl_gles2_renderer_is_mediacodec_supported(FLGLES2Renderer *r)
{
    int supported = 0;
    if (!r)
        return 0;
    pthread_mutex_lock(&r->mutex);
    supported = (!r->dead && !r->mc_failed && r->oes_program && r->mc_surface) ? 1 : 0;
    pthread_mutex_unlock(&r->mutex);
    return supported;
}

jobject fl_gles2_renderer_get_mediacodec_surface(JNIEnv *env,
                                                 FLGLES2Renderer *r)
{
    jobject surface = NULL;
    if (!env || !r)
        return NULL;
    pthread_mutex_lock(&r->mutex);
    if (!r->dead && !r->mc_failed && r->mc_surface) {
        surface = (*env)->NewLocalRef(env, r->mc_surface);
        if (mc2_exception(env, "surface local ref"))
            surface = NULL;
    }
    pthread_mutex_unlock(&r->mutex);
    return surface;
}
