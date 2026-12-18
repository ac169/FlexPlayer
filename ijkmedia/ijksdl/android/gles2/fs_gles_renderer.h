
/* SPDX-License-Identifier: LGPL-2.1-or-later */
#ifndef FS_GLES2_RENDERER_H
#define FS_GLES2_RENDERER_H

#include "../vulkan/fs_vulkan_renderer.h"
#include "ijksdl/ijksdl_gpu.h"

#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <android/native_window.h>
#include <jni.h>
#include <libavutil/frame.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct FSGLES2Renderer FSGLES2Renderer;

FSGLES2Renderer *fs_gles2_renderer_create(void);
void fs_gles2_renderer_destroy(FSGLES2Renderer *r);

int fs_gles2_renderer_set_surface(FSGLES2Renderer *r,
                                  ANativeWindow *window);

int fs_gles2_renderer_display(FSGLES2Renderer *r,
                              const AVFrame *frame,
                              int disp_w, int disp_h,
                              int rotate_degrees,
                              int sar_num, int sar_den);

int fs_gles2_renderer_display_sub_overlay(FSGLES2Renderer *r);

void fs_gles2_renderer_set_sub_overlay(
        FSGLES2Renderer *r, SDL_TextureOverlay *overlay);

SDL_TextureOverlay *fs_gles2_renderer_get_sub_overlay(
        FSGLES2Renderer *r);

/* Borrowed shell; player owns SDL_GPUFreeP().
 * Detach before destroying renderer. */
SDL_GPU *fs_gles2_renderer_get_gpu(FSGLES2Renderer *r);
void fs_gles2_renderer_detach_gpu(FSGLES2Renderer *r);

void fs_gles2_renderer_set_scaling_mode(FSGLES2Renderer *r, int mode);
int fs_gles2_renderer_get_scaling_mode(FSGLES2Renderer *r);

void fs_gles2_renderer_set_rotate_degrees(
        FSGLES2Renderer *r, float x, float y, float z);

void fs_gles2_renderer_set_color_adjust(
        FSGLES2Renderer *r,
        float brightness, float saturation, float contrast);

void fs_gles2_renderer_set_background_color(
        FSGLES2Renderer *r, int red, int green, int blue);

void fs_gles2_renderer_set_background_image(
        FSGLES2Renderer *r, const void *pixels, int width, int height);

void fs_gles2_renderer_set_background_blur(
        FSGLES2Renderer *r, int iterations, float sigma);

void fs_gles2_renderer_set_allow_hdr_display(
        FSGLES2Renderer *r, int allow);

int fs_gles2_renderer_is_hdr_content(FSGLES2Renderer *r);
int fs_gles2_renderer_is_hdr_display_active(FSGLES2Renderer *r);

int fs_gles2_renderer_take_snapshot(
        FSGLES2Renderer *r, int type,
        int *out_w, int *out_h, void **out_pixels);

/* MediaCodec Surface/OES path is disabled. */
int fs_gles2_renderer_is_mediacodec_supported(FSGLES2Renderer *r);
jobject fs_gles2_renderer_get_mediacodec_surface(
        JNIEnv *env, FSGLES2Renderer *r);

#ifdef __cplusplus
}
#endif

#endif /* FS_GLES2_RENDERER_H */
