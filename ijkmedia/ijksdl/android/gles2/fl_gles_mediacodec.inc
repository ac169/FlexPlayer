/* SPDX-License-Identifier: LGPL-2.1-or-later
 * Private MediaCodec OES implementation included by fl_gles_renderer.c (not a separate TU).
 */

static int has_es2_extension(const char *wanted)
{
    const char *extensions = (const char *)glGetString(GL_EXTENSIONS);
    if (!extensions)
        return 0;
    size_t length = strlen(wanted);
    const char *match = extensions;
    while ((match = strstr(match, wanted)) != NULL) {
        if ((match == extensions || match[-1] == ' ') &&
            (match[length] == ' ' || match[length] == '\0'))
            return 1;
        match += length;
    }
    return 0;
}

static int mc2_exception(JNIEnv *env, const char *where)
{
    if (!(*env)->ExceptionCheck(env))
        return 0;
    (*env)->ExceptionDescribe(env);
    (*env)->ExceptionClear(env);
    LOGE("[GLES2] MediaCodec JNI exception: %s", where);
    return 1;
}

static jobject mc2_global(JNIEnv *env, jobject local)
{
    if (mc2_exception(env, "create local") || !local)
        return NULL;
    jobject global = (*env)->NewGlobalRef(env, local);
    int error = mc2_exception(env, "retain global");
    (*env)->DeleteLocalRef(env, local);
    return error ? NULL : global;
}

static void mc2_cleanup(FLGLES2Renderer *r)
{
    JNIEnv *env = NULL;
    if (!r->mc_class && !r->mc_helper && !r->mc_surface && !r->mc_matrix)
        return;
    if (SDL_JNI_SetupThreadEnv(&env) != JNI_OK || !env) {
        LOGE("[GLES2] MediaCodec cleanup: VM attachment failed");
        return;
    }
    if (r->mc_helper && r->mc_release) {
        (*env)->CallVoidMethod(env, r->mc_helper, r->mc_release);
        mc2_exception(env, "release");
    }
    if (r->mc_surface) (*env)->DeleteGlobalRef(env, r->mc_surface);
    if (r->mc_matrix)  (*env)->DeleteGlobalRef(env, r->mc_matrix);
    if (r->mc_helper)  (*env)->DeleteGlobalRef(env, r->mc_helper);
    if (r->mc_class)   (*env)->DeleteGlobalRef(env, r->mc_class);
    r->mc_surface = r->mc_helper = NULL;
    r->mc_class = NULL;
    r->mc_matrix = NULL;
}

static int mc2_init(FLGLES2Renderer *r)
{
    JNIEnv *env = NULL;
    if (!r->oes_program || SDL_JNI_SetupThreadEnv(&env) != JNI_OK || !env)
        return 0;

    r->mc_class = (jclass)mc2_global(env, (*env)->FindClass(env,
        "com/acbot/flexplayer/player/FLGLESCodecSurface"));
    if (!r->mc_class)
        goto fail;

    jmethodID ctor = (*env)->GetMethodID(env, r->mc_class, "<init>", "(I)V");
    if (mc2_exception(env, "constructor lookup") || !ctor) goto fail;
    r->mc_release = (*env)->GetMethodID(env, r->mc_class, "release", "()V");
    if (mc2_exception(env, "release lookup") || !r->mc_release) goto fail;
    r->mc_latch = (*env)->GetMethodID(env, r->mc_class, "latch", "([FI)Z");
    if (mc2_exception(env, "latch lookup") || !r->mc_latch) goto fail;
    jmethodID surface = (*env)->GetMethodID(env, r->mc_class, "getSurface", "()Landroid/view/Surface;");
    if (mc2_exception(env, "surface lookup") || !surface) goto fail;

    glActiveTexture(GL_TEXTURE0);
    glGenTextures(1, &r->external_texture);
    glBindTexture(GL_TEXTURE_EXTERNAL_OES, r->external_texture);
    glTexParameteri(GL_TEXTURE_EXTERNAL_OES, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_EXTERNAL_OES, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_EXTERNAL_OES, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_EXTERNAL_OES, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_EXTERNAL_OES, 0);
    if (!r->external_texture || glGetError() != GL_NO_ERROR) goto fail;

    jobject helper = (*env)->NewObject(env, r->mc_class, ctor, (jint)r->external_texture);
    if (mc2_exception(env, "helper constructor") || !helper) goto fail;
    r->mc_helper = (*env)->NewGlobalRef(env, helper);
    int retain_error = mc2_exception(env, "helper global ref");
    if (retain_error || !r->mc_helper) {
        (*env)->CallVoidMethod(env, helper, r->mc_release);
        mc2_exception(env, "unretained helper release");
    }
    (*env)->DeleteLocalRef(env, helper);
    if (retain_error || !r->mc_helper) goto fail;

    r->mc_surface = mc2_global(env, (*env)->CallObjectMethod(env, r->mc_helper, surface));
    if (!r->mc_surface) goto fail;
    r->mc_matrix = (jfloatArray)mc2_global(env, (*env)->NewFloatArray(env, 16));
    r->mc_last = av_frame_alloc();
    if (!r->mc_matrix || !r->mc_last || glGetError() != GL_NO_ERROR) goto fail;
    return 1;

fail:
    LOGE("[GLES2] MediaCodec OES initialization failed; software decode remains available");
    mc2_cleanup(r);
    return 0;
}

static int mc2_upload(FLGLES2Renderer *r, const AVFrame *f)
{
    if (!r->mc_surface || r->mc_failed || !f->data[3])
        return -1;
    if (f->color_primaries == AVCOL_PRI_BT2020 || f->colorspace == AVCOL_SPC_BT2020_NCL ||
        f->colorspace == AVCOL_SPC_BT2020_CL || f->color_trc == AVCOL_TRC_SMPTE2084 ||
        f->color_trc == AVCOL_TRC_ARIB_STD_B67) {
        LOGE("[GLES2] MediaCodec OES rejects HDR/BT2020");
        r->mc_failed = 1;
        return -1;
    }
    if (r->mc_last->data[3] == f->data[3])
        return (r->have_frame && r->video_format == AV_PIX_FMT_MEDIACODEC) ? 0 : -1;

    JNIEnv *env = NULL;
    if (SDL_JNI_SetupThreadEnv(&env) != JNI_OK || !env)
        return -1;
    av_frame_unref(r->mc_last);
    if (av_frame_ref(r->mc_last, f) < 0)
        return -1;

    AVMediaCodecBuffer *buffer = (AVMediaCodecBuffer *)f->data[3];
    if (av_mediacodec_release_buffer(buffer, 1) < 0) {
        LOGE("[GLES2] MediaCodec render release failed");
        r->mc_failed = 1;
        return -1;
    }
    jboolean ready = (*env)->CallBooleanMethod(env, r->mc_helper, r->mc_latch,
                                              r->mc_matrix, (jint)500);
    if (mc2_exception(env, "latch") || !ready) {
        LOGE("[GLES2] MediaCodec frame wait/update failed (500ms)");
        r->mc_failed = 1;
        return -1;
    }
    (*env)->GetFloatArrayRegion(env, r->mc_matrix, 0, 16, r->tex_matrix);
    if (mc2_exception(env, "transform matrix") || glGetError() != GL_NO_ERROR) {
        LOGE("[GLES2] MediaCodec update GL/matrix failure");
        r->mc_failed = 1;
        return -1;
    }
    for (int i = 0; i < 16; i++) {
        if (!isfinite(r->tex_matrix[i])) {
            r->mc_failed = 1;
            return -1;
        }
    }
    r->video_width = f->width;
    r->video_height = f->height;
    r->video_format = AV_PIX_FMT_MEDIACODEC;
    r->have_frame = 1;
    ++r->oes_frames;
    if (r->oes_frames == 1 || r->oes_frames % 300 == 0)
        LOGI("[GLES2] MediaCodec OES consumed: oes_frames=%lu cpu_uploads=%lu",
             r->oes_frames, r->cpu_uploads);
    return 0;
}
