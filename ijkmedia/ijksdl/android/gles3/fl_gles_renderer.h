/* SPDX-License-Identifier: LGPL-2.1-or-later */
#ifndef FL_GLES3_RENDERER_H
#define FL_GLES3_RENDERER_H
#include "../vulkan/fl_vulkan_renderer.h"
#include "ijksdl/ijksdl_gpu.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct FLGLES3Renderer FLGLES3Renderer;
FLGLES3Renderer *fl_gles3_renderer_create(void);
void fl_gles3_renderer_destroy(FLGLES3Renderer *r);
int fl_gles3_renderer_set_surface(FLGLES3Renderer *r, ANativeWindow *window);
int fl_gles3_renderer_display(FLGLES3Renderer *r, const AVFrame *frame, int disp_w, int disp_h,
                             int rotate_degrees, int sar_num, int sar_den);
int fl_gles3_renderer_display_sub_overlay(FLGLES3Renderer *r);
void fl_gles3_renderer_set_sub_overlay(FLGLES3Renderer *r, SDL_TextureOverlay *overlay);
SDL_TextureOverlay *fl_gles3_renderer_get_sub_overlay(FLGLES3Renderer *r);
/* Borrowed shell; player owns SDL_GPUFreeP. Detach before destroying renderer. */
SDL_GPU *fl_gles3_renderer_get_gpu(FLGLES3Renderer *r);
void fl_gles3_renderer_detach_gpu(FLGLES3Renderer *r);
void fl_gles3_renderer_set_scaling_mode(FLGLES3Renderer *r, int mode);
int fl_gles3_renderer_get_scaling_mode(FLGLES3Renderer *r);
void fl_gles3_renderer_set_rotate_degrees(FLGLES3Renderer *r, float x, float y, float z);
void fl_gles3_renderer_set_color_adjust(FLGLES3Renderer *r, float brightness, float saturation,
                                       float contrast);
void fl_gles3_renderer_set_background_color(FLGLES3Renderer *r, int red, int green, int blue);
void fl_gles3_renderer_set_background_image(FLGLES3Renderer *r, const void *pixels, int width,
                                           int height);
void fl_gles3_renderer_set_background_blur(FLGLES3Renderer *r, int iterations, float sigma);
void fl_gles3_renderer_set_allow_hdr_display(FLGLES3Renderer *r, int allow);
int fl_gles3_renderer_is_hdr_content(FLGLES3Renderer *r);
int fl_gles3_renderer_is_hdr_display_active(FLGLES3Renderer *r);
int fl_gles3_renderer_take_snapshot(FLGLES3Renderer *r, int type, int *out_w, int *out_h,
                                   void **out_pixels);
/* Hardware capability is SDR-only; reject BT2020/PQ/HLG before codec open.
 * Decoder Surface is independent of the output window. Getter returns a NEW
 * JNI local reference; caller owns DeleteLocalRef. */
int fl_gles3_renderer_is_mediacodec_supported(FLGLES3Renderer *r);
jobject fl_gles3_renderer_get_mediacodec_surface(JNIEnv *env, FLGLES3Renderer *r);
#ifdef __cplusplus
}
#endif
#endif
