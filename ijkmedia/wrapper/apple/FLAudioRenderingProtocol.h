/*
 * FLAudioRenderingProtocol.h
 *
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

#ifndef FLAudioRenderingProtocol_h
#define FLAudioRenderingProtocol_h

#import <Foundation/Foundation.h>

#define FLAudioSpecS16      0x8010  /**< Signed 16-bit samples */

typedef void (*FLAudioCallback) (void *userdata, uint8_t * stream, int len);

@interface FLAudioSpec : NSObject

@property (nonatomic, assign) int freq;                   /**< DSP frequency -- samples per second */
@property (nonatomic, assign) uint16_t format;            /**< Audio data format */
@property (nonatomic, assign) uint8_t channels;           /**< Number of channels: 1 mono, 2 stereo */
@property (nonatomic, assign) uint8_t silence;            /**< Audio buffer silence value (calculated) */
@property (nonatomic, assign) uint16_t samples;           /**< Audio buffer size in samples (power of 2) */
@property (nonatomic, assign) uint16_t padding;           /**< NOT USED. Necessary for some compile environments */
@property (nonatomic, assign) uint32_t size;              /**< Audio buffer size in bytes (calculated) */
@property (nonatomic, assign) FLAudioCallback callback;
@property (nonatomic, assign) void *userdata;

@end

@protocol FLAudioRenderingProtocol <NSObject>

- (BOOL)isSupportAudioSpec:(FLAudioSpec *)aSpec err:(NSError **)outErr;
- (void)play;
- (void)pause;
- (void)flush;
- (void)stop;
- (void)close;
- (void)setPlaybackRate:(float)playbackRate;
- (void)setPlaybackVolume:(float)playbackVolume;
- (double)get_latency_seconds;

@property (nonatomic, readonly) FLAudioSpec * spec;
@property (nonatomic, assign) BOOL automaticallySetupAudioSession;

@end

#endif /* FLAudioRenderingProtocol_h */
