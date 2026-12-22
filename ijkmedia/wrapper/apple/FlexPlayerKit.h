/*
 * FlexPlayerKit.h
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

#ifndef FlexPlayerKit_h
#define FlexPlayerKit_h

#import <TargetConditionals.h>
#if TARGET_OS_IOS || TARGET_OS_TV
#import <UIKit/UIKit.h>
#else
#import <AppKit/AppKit.h>
#endif

#import <FlexPlayer/FLMediaPlayback.h>
#import <FlexPlayer/FLMonitor.h>
#import <FlexPlayer/FLOptions.h>
#import <FlexPlayer/FlexPlayer.h>
#import <FlexPlayer/FLMediaModule.h>
#import <FlexPlayer/FLNotificationManager.h>
#import <FlexPlayer/FLKVOController.h>
#import <FlexPlayer/FLVideoOutputProtocol.h>
#import <FlexPlayer/FLVideoRenderingProtocol.h>
#import <FlexPlayer/FLVideoRenderView.h>
#import <FlexPlayer/FLAudioRenderingProtocol.h>
#import <FlexPlayer/FLAudioRendering.h>
#endif /* FlexPlayerKit_h */
