/*
 * ijkmeta.h
 *
 * Copyright (c) 2014 Bilibili
 * Copyright (c) 2014 Zhang Rui <bbcallen@gmail.com>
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

#ifndef FLEXPLAYER__IJKMETA_H
#define FLEXPLAYER__IJKMETA_H

#include <stdint.h>
#include <stdlib.h>

// media meta
#define FLM_KEY_FORMAT             "format"
#define FLM_KEY_DURATION_US        "duration_us"
#define FLM_KEY_START_US           "start_us"
#define FLM_KEY_BITRATE            "bitrate"
#define FLM_KEY_VIDEO_STREAM       "video"
#define FLM_KEY_AUDIO_STREAM       "audio"
#define FLM_KEY_TIMEDTEXT_STREAM   "timedtext"

// stream meta
#define FLM_KEY_TYPE               "type"
#define FLM_VAL_TYPE__VIDEO        "video"
#define FLM_VAL_TYPE__AUDIO        "audio"
#define FLM_VAL_TYPE__TIMEDTEXT    "timedtext"
#define FLM_VAL_TYPE__CHAPTER      "chapter"
#define FLM_VAL_TYPE__UNKNOWN      "unknown"
#define FLM_META_KEY_ID            "id"
#define FLM_META_KEY_START         "start"
#define FLM_META_KEY_END           "end"
#define FLM_META_KEY_TITLE         "title"

#define FLM_KEY_LANGUAGE           "language"
#define FLM_KEY_TITLE              "title"
#define FLM_KEY_STREAM_IDX         "stream_idx"
#define FLM_KEY_ARTIST             "artist"
#define FLM_KEY_ALBUM              "album"
#define FLM_KEY_TYER               "TYER"
#define FLM_KEY_ENCODER            "encoder"
#define FLM_KEY_MINOR_VER          "minor_version"
#define FLM_KEY_COMPATIBLE_BRANDS  "compatible_brands"
#define FLM_KEY_MAJOR_BRAND        "major_brand"
#define FLM_KEY_LYRICS             "LYRICS"
#define FLM_KEY_DESCRIBE           "describe"
#define FLM_KEY_CODEC_NAME         "codec_name"
#define FLM_KEY_CODEC_PROFILE      "codec_profile"
#define FLM_KEY_CODEC_LEVEL        "codec_level"
#define FLM_KEY_CODEC_LONG_NAME    "codec_long_name"
#define FLM_KEY_CODEC_PIXEL_FORMAT "codec_pixel_format"
#define FLM_KEY_CODEC_PROFILE_ID   "codec_profile_id"

#define FLM_KEY_ICY_BR             "icy-br"
#define FLM_KEY_ICY_DESC           "icy-description"
#define FLM_KEY_ICY_GENRE          "icy-genre"
#define FLM_KEY_ICY_NAME           "icy-name"
#define FLM_KEY_ICY_PUB            "icy-pub"
#define FLM_KEY_ICY_URL            "icy-url"
#define FLM_KEY_ICY_ST             "StreamTitle"
#define FLM_KEY_ICY_SU             "StreamUrl"

// stream: video
#define FLM_KEY_WIDTH          "width"
#define FLM_KEY_HEIGHT         "height"
#define FLM_KEY_FPS_NUM        "fps_num"
#define FLM_KEY_FPS_DEN        "fps_den"
#define FLM_KEY_TBR_NUM        "tbr_num"
#define FLM_KEY_TBR_DEN        "tbr_den"
#define FLM_KEY_SAR_NUM        "sar_num"
#define FLM_KEY_SAR_DEN        "sar_den"
#define FLM_KEY_COLOR_SPACE     "color_space"
#define FLM_KEY_COLOR_RANGE     "color_range"
#define FLM_KEY_COLOR_PRIMARIES "color_primaries"
#define FLM_KEY_COLOR_TRANSFER  "color_transfer"
#define FLM_KEY_CHROMA_LOCATION "chroma_location"

// stream: audio
#define FLM_KEY_SAMPLE_RATE    "sample_rate"
//#define FLM_KEY_CHANNEL_LAYOUT "channel_layout"

#define FLM_KEY_EX_SUBTITLE_URL "ex_subtile_url"
// reserved for user
#define FLM_KEY_STREAMS        "streams"

struct AVFormatContext;
struct FFPlayer;
struct VideoState;
typedef struct IjkMediaMeta IjkMediaMeta;

IjkMediaMeta *ijkmeta_create(void);
void ijkmeta_reset(IjkMediaMeta *meta);
void ijkmeta_destroy(IjkMediaMeta *meta);
void ijkmeta_destroy_p(IjkMediaMeta **meta);

void ijkmeta_lock(IjkMediaMeta *meta);
void ijkmeta_unlock(IjkMediaMeta *meta);

void ijkmeta_append_child_l(IjkMediaMeta *meta, IjkMediaMeta *child);
void ijkmeta_set_int64_l(IjkMediaMeta *meta, const char *name, int64_t value);
void ijkmeta_set_string_l(IjkMediaMeta *meta, const char *name, const char *value);
int ijkmeta_update_icy_from_avformat_context_l(IjkMediaMeta *meta, struct AVFormatContext *ic);
void ijkmeta_set_avformat_context_l(IjkMediaMeta *meta, struct AVFormatContext *ic);

// must be freed with free();
const char   *ijkmeta_get_string_l(IjkMediaMeta *meta, const char *name);
int64_t       ijkmeta_get_int64_l(IjkMediaMeta *meta, const char *name, int64_t defaultValue);
size_t        ijkmeta_get_children_count_l(IjkMediaMeta *meta);
// do not free
IjkMediaMeta *ijkmeta_get_child_l(IjkMediaMeta *meta, size_t index);

#endif//FLEXPLAYER__IJKMETA_H
