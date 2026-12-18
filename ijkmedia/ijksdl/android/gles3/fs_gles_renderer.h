/* SPDX-License-Identifier: LGPL-2.1-or-later */
#ifndef FS_GLES3_RENDERER_H
#define FS_GLES3_RENDERER_H
#include "../vulkan/fs_vulkan_renderer.h"
#include "ijksdl/ijksdl_gpu.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct FSGLES3Renderer FSGLES3Renderer;
FSGLES3Renderer *fs_gles3_renderer_create(void);
void fs_gles3_renderer_destroy(FSGLES3Renderer *r);
int fs_gles3_renderer_set_surface(FSGLES3Renderer *r, ANativeWindow *window);
int fs_gles3_renderer_display(FSGLES3Renderer *r, const AVFrame *frame, int disp_w, int disp_h,
                             int rotate_degrees, int sar_num, int sar_den);
int fs_gles3_renderer_display_sub_overlay(FSGLES3Renderer *r);
void fs_gles3_renderer_set_sub_overlay(FSGLES3Renderer *r, SDL_TextureOverlay *overlay);
SDL_TextureOverlay *fs_gles3_renderer_get_sub_overlay(FSGLES3Renderer *r);
/* Borrowed shell; player owns SDL_GPUFreeP. Detach before destroying renderer. */
SDL_GPU *fs_gles3_renderer_get_gpu(FSGLES3Renderer *r);
void fs_gles3_renderer_detach_gpu(FSGLES3Renderer *r);
void fs_gles3_renderer_set_scaling_mode(FSGLES3Renderer *r, int mode);
int fs_gles3_renderer_get_scaling_mode(FSGLES3Renderer *r);
void fs_gles3_renderer_set_rotate_degrees(FSGLES3Renderer *r, float x, float y, float z);
void fs_gles3_renderer_set_color_adjust(FSGLES3Renderer *r, float brightness, float saturation,
                                       float contrast);
void fs_gles3_renderer_set_background_color(FSGLES3Renderer *r, int red, int green, int blue);
void fs_gles3_renderer_set_background_image(FSGLES3Renderer *r, const void *pixels, int width,
                                           int height);
void fs_gles3_renderer_set_background_blur(FSGLES3Renderer *r, int iterations, float sigma);
void fs_gles3_renderer_set_allow_hdr_display(FSGLES3Renderer *r, int allow);
int fs_gles3_renderer_is_hdr_content(FSGLES3Renderer *r);
int fs_gles3_renderer_is_hdr_display_active(FSGLES3Renderer *r);
int fs_gles3_renderer_take_snapshot(FSGLES3Renderer *r, int type, int *out_w, int *out_h,
                                   void **out_pixels);
/* Hardware capability is SDR-only; reject BT2020/PQ/HLG before codec open.
 * Decoder Surface is independent of the output window. Getter returns a NEW
 * JNI local reference; caller owns DeleteLocalRef. */
int fs_gles3_renderer_is_mediacodec_supported(FSGLES3Renderer *r);
jobject fs_gles3_renderer_get_mediacodec_surface(JNIEnv *env, FSGLES3Renderer *r);
#ifdef __cplusplus
}
#endif
#endif
