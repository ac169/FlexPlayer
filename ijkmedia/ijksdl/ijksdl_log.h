/*****************************************************************************
 * ijksdl_log.h
 *****************************************************************************
 *
 * Copyright (c) 2015 Bilibili
 * Copyright (c) 2015 Zhang Rui <bbcallen@gmail.com>
 * Copyright (c) 2019 debugly <qianlongxu@gmail.com>
 *
 * This file is part of FlexPlayer.
 *
 * FlexPlayer is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * FlexPlayer is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with FlexPlayer; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA
 */

#ifndef FLSDL__IJKSDL_LOG_H
#define FLSDL__IJKSDL_LOG_H

#include <stdio.h>

#ifdef __ANDROID__

#include <android/log.h>
#include "ijksdl_extra_log.h"

#define FL_LOG_UNKNOWN     ANDROID_LOG_UNKNOWN
#define FL_LOG_DEFAULT     ANDROID_LOG_DEFAULT

#define FL_LOG_VERBOSE     ANDROID_LOG_VERBOSE
#define FL_LOG_DEBUG       ANDROID_LOG_DEBUG
#define FL_LOG_INFO        ANDROID_LOG_INFO
#define FL_LOG_WARN        ANDROID_LOG_WARN
#define FL_LOG_ERROR       ANDROID_LOG_ERROR
#define FL_LOG_FATAL       ANDROID_LOG_FATAL
#define FL_LOG_SILENT      ANDROID_LOG_SILENT

#ifdef EXTRA_LOG_PRINT
#define VLOG(level, TAG, ...)    ffp_log_extra_vprint(level, TAG, __VA_ARGS__)
#define ALOG(level, TAG, ...)    ffp_log_extra_print(level, TAG, __VA_ARGS__)
#else
#define VLOG(level, TAG, ...)    ((void)__android_log_vprint(level, TAG, __VA_ARGS__))
#define ALOG(level, TAG, ...)    ((void)__android_log_print(level, TAG, __VA_ARGS__))
#endif

#else

#define FL_LOG_UNKNOWN     0
#define FL_LOG_DEFAULT     1

#define FL_LOG_VERBOSE     2
#define FL_LOG_DEBUG       3
#define FL_LOG_INFO        4
#define FL_LOG_WARN        5
#define FL_LOG_ERROR       6
#define FL_LOG_FATAL       7
#define FL_LOG_SILENT      8

#ifdef __APPLE__

#include "ijksdl_extra_log.h"

#define VLOG(level, TAG, ...)    ffp_apple_log_extra_vprint(level, TAG, __VA_ARGS__)
#define ALOG(level, TAG, ...)    ffp_apple_log_extra_print(level, TAG, __VA_ARGS__)

#else

#define VLOG(level, TAG, ...)    ((void)vprintf(__VA_ARGS__))
#define ALOG(level, TAG, ...)    ((void)printf(__VA_ARGS__))

#endif

#endif

#define FL_LOG_TAG "FlexPlayer"

#define VLOGV(...)  VLOG(FL_LOG_VERBOSE,   FL_LOG_TAG, __VA_ARGS__)
#define VLOGD(...)  VLOG(FL_LOG_DEBUG,     FL_LOG_TAG, __VA_ARGS__)
#define VLOGI(...)  VLOG(FL_LOG_INFO,      FL_LOG_TAG, __VA_ARGS__)
#define VLOGW(...)  VLOG(FL_LOG_WARN,      FL_LOG_TAG, __VA_ARGS__)
#define VLOGE(...)  VLOG(FL_LOG_ERROR,     FL_LOG_TAG, __VA_ARGS__)

#define ALOGV(...)  ALOG(FL_LOG_VERBOSE,   FL_LOG_TAG, __VA_ARGS__)
#define ALOGD(...)  ALOG(FL_LOG_DEBUG,     FL_LOG_TAG, __VA_ARGS__)
#define ALOGI(...)  ALOG(FL_LOG_INFO,      FL_LOG_TAG, __VA_ARGS__)
#define ALOGW(...)  ALOG(FL_LOG_WARN,      FL_LOG_TAG, __VA_ARGS__)
#define ALOGE(...)  ALOG(FL_LOG_ERROR,     FL_LOG_TAG, __VA_ARGS__)
#define LOG_ALWAYS_FATAL(...)   do { ALOGE(__VA_ARGS__); exit(1); } while (0)

#endif
