/*
 * FLAudioRendering.h
 *
 * Copyright (c) 2023 debugly <qianlongxu@gmail.com>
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

// you can use below mthods, create ijk internal render view.

#import <FlexPlayer/FLAudioRenderingProtocol.h>

NS_ASSUME_NONNULL_BEGIN

@interface FLAudioRendering : NSObject

+ (id<FLAudioRenderingProtocol>)createAudioUnitRendering;
+ (id<FLAudioRenderingProtocol>)createAudioQueueRendering;

@end

NS_ASSUME_NONNULL_END
