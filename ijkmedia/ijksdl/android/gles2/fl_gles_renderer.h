
/* SPDX-License-Identifier: LGPL-2.1-or-later */
#ifndef FL_GLES2_RENDERER_H
#define FL_GLES2_RENDERER_H

#include "../vulkan/fl_vulkan_renderer.h"
#include "ijksdl/ijksdl_gpu.h"

#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <android/native_window.h>
#include <jni.h>
#include <libavutil/frame.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct FLGLES2Renderer FLGLES2Renderer;

FLGLES2Renderer *fl_gles2_renderer_create(void);
void fl_gles2_renderer_destroy(FLGLES2Renderer *r);

int fl_gles2_renderer_set_surface(FLGLES2Renderer *r,
                                  ANativeWindow *window);

int fl_gles2_renderer_display(FLGLES2Renderer *r,
                              const AVFrame *frame,
                              int disp_w, int disp_h,
                              int rotate_degrees,
                              int sar_num, int sar_den);

int fl_gles2_renderer_display_sub_overlay(FLGLES2Renderer *r);

void fl_gles2_renderer_set_sub_overlay(
        FLGLES2Renderer *r, SDL_TextureOverlay *overlay);

SDL_TextureOverlay *fl_gles2_renderer_get_sub_overlay(
        FLGLES2Renderer *r);

/* Borrowed shell; player owns SDL_GPUFreeP().
 * Detach before destroying renderer. */
SDL_GPU *fl_gles2_renderer_get_gpu(FLGLES2Renderer *r);
void fl_gles2_renderer_detach_gpu(FLGLES2Renderer *r);

void fl_gles2_renderer_set_scaling_mode(FLGLES2Renderer *r, int mode);
int fl_gles2_renderer_get_scaling_mode(FLGLES2Renderer *r);

void fl_gles2_renderer_set_rotate_degrees(
        FLGLES2Renderer *r, float x, float y, float z);

void fl_gles2_renderer_set_color_adjust(
        FLGLES2Renderer *r,
        float brightness, float saturation, float contrast);

void fl_gles2_renderer_set_background_color(
        FLGLES2Renderer *r, int red, int green, int blue);

void fl_gles2_renderer_set_background_image(
        FLGLES2Renderer *r, const void *pixels, int width, int height);

void fl_gles2_renderer_set_background_blur(
        FLGLES2Renderer *r, int iterations, float sigma);

void fl_gles2_renderer_set_allow_hdr_display(
        FLGLES2Renderer *r, int allow);

int fl_gles2_renderer_is_hdr_content(FLGLES2Renderer *r);
int fl_gles2_renderer_is_hdr_display_active(FLGLES2Renderer *r);

int fl_gles2_renderer_take_snapshot(
        FLGLES2Renderer *r, int type,
        int *out_w, int *out_h, void **out_pixels);

/* MediaCodec Surface/OES path is disabled. */
int fl_gles2_renderer_is_mediacodec_supported(FLGLES2Renderer *r);
jobject fl_gles2_renderer_get_mediacodec_surface(
        JNIEnv *env, FLGLES2Renderer *r);

#ifdef __cplusplus
}
#endif

#endif /* FL_GLES2_RENDERER_H */
