/*
 * FLMediaPlayback.m
 *
 * Copyright (c) 2013 Bilibili
 * Copyright (c) 2013 Zhang Rui <bbcallen@gmail.com>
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

#import "FLMediaPlayback.h"

NSString *const FlexPlayerIsPreparedToPlayNotification = @"FlexPlayerIsPreparedToPlayNotification";

NSString *const FlexPlayerDidFinishNotification = @"FlexPlayerDidFinishNotification";
NSString *const FlexPlayerDidFinishReasonUserInfoKey =
    @"FlexPlayerDidFinishReasonUserInfoKey";
NSString *const FlexPlayerPlaybackStateDidChangeNotification = @"FlexPlayerPlaybackStateDidChangeNotification";

NSString *const FlexPlayerLoadStateDidChangeNotification = @"FlexPlayerLoadStateDidChangeNotification";

NSString *const FlexPlayerBufferingDidChangeNotification = @"FlexPlayerBufferingDidChangeNotification";

NSString *const FlexPlayerCurrentPlaybackTimeDidChangeNotification = @"FlexPlayerCurrentPlaybackTimeDidChangeNotification";

NSString *const FlexPlayerNaturalSizeAvailableNotification = @"FlexPlayerNaturalSizeAvailableNotification";
NSString *const FlexPlayerZRotateAvailableNotification = @"FlexPlayerZRotateAvailableNotification";
NSString *const FlexPlayerNoCodecFoundNotification = @"FlexPlayerNoCodecFoundNotification";

NSString *const FlexPlayerVideoDecoderOpenNotification = @"FlexPlayerVideoDecoderOpenNotification";

NSString *const FlexPlayerFirstVideoFrameRenderedNotification = @"FlexPlayerFirstVideoFrameRenderedNotification";
NSString *const FlexPlayerFirstAudioFrameRenderedNotification = @"FlexPlayerFirstAudioFrameRenderedNotification";
NSString *const FlexPlayerFirstAudioFrameDecodedNotification  = @"FlexPlayerFirstAudioFrameDecodedNotification";
NSString *const FlexPlayerFirstVideoFrameDecodedNotification  = @"FlexPlayerFirstVideoFrameDecodedNotification";
NSString *const FlexPlayerOpenInputNotification               = @"FlexPlayerOpenInputNotification";
NSString *const FlexPlayerFindStreamInfoNotification          = @"FlexPlayerFindStreamInfoNotification";
NSString *const FlexPlayerComponentOpenNotification           = @"FlexPlayerComponentOpenNotification";

NSString *const FlexPlayerDirectDisplayHDRSupporttedDidChangeNotification = @"FlexPlayerDirectDisplayHDRSupporttedDidChangeNotification";
NSString *const FlexPlayerDirectDisplayHDRSupporttedDidChangeUserInfoKey = @"FlexPlayerDirectDisplayHDRSupporttedDidChangeUserInfoKey";

NSString *const FlexPlayerDidSeekCompleteNotification = @"FlexPlayerDidSeekCompleteNotification";
//FlexPlayerDidSeekCompleteNotification's userInfo
NSString *const FlexPlayerDidSeekCompleteTargetKey = @"FlexPlayerDidSeekCompleteTargetKey";
//FlexPlayerDidSeekCompleteNotification's userInfo
NSString *const FlexPlayerDidSeekCompleteErrorKey = @"FlexPlayerDidSeekCompleteErrorKey";

NSString *const FlexPlayerAccurateSeekCompleteNotification = @"FlexPlayerAccurateSeekCompleteNotification";
//FlexPlayerAccurateSeekCompleteNotification's userInfo
NSString *const FlexPlayerDidAccurateSeekCompleteCurPos = @"FlexPlayerDidAccurateSeekCompleteCurPos";

NSString *const FlexPlayerSeekAudioStartNotification  = @"FlexPlayerSeekAudioStartNotification";
NSString *const FlexPlayerSeekVideoStartNotification  = @"FlexPlayerSeekVideoStartNotification";

NSString *const FlexPlayerSelectedStreamDidChangeNotification =
    @"FlexPlayerSelectedStreamDidChangeNotification";
NSString *const FlexPlayerAfterSeekFirstVideoFrameDisplayNotification = @"FlexPlayerAfterSeekFirstVideoFrameDisplayNotification";

NSString *const FlexPlayerPictureInPictureStateDidChangeNotification = @"FlexPlayerPictureInPictureStateDidChangeNotification";
NSString *const FlexPlayerPictureInPictureErrorUserInfoKey = @"FlexPlayerPictureInPictureErrorUserInfoKey";

NSString *const FlexPlayerVideoDecoderFatalNotification = @"FlexPlayerVideoDecoderFatalNotification";

NSString *const FlexPlayerRecvWarningNotification = @"FlexPlayerRecvWarningNotification";

NSString *const FlexPlayerWarningReasonUserInfoKey = @"FlexPlayerWarningReasonUserInfoKey";

NSString *const FlexPlayerSelectingStreamIDUserInfoKey = @"stream-id";
NSString *const FlexPlayerPreSelectingStreamIDUserInfoKey = @"pre-stream-id";
NSString *const FlexPlayerSelectingStreamErrUserInfoKey = @"err-code";
NSString *const FlexPlayerSelectingStreamDidFailed = @"FlexPlayerSelectingStreamDidFailed";

NSString *const FlexPlayerICYMetaChangedNotification = @"FlexPlayerICYMetaChangedNotification";

@implementation FLMediaUrlOpenData {
    NSString *_url;
    BOOL _handled;
    BOOL _urlChanged;
}

- (id)initWithUrl:(NSString *)url
            event:(FLMediaEvent)event
     segmentIndex:(int)segmentIndex
     retryCounter:(int)retryCounter
{
    self = [super init];
    if (self) {
        self->_url          = url;
        self->_event        = event;
        self->_segmentIndex = segmentIndex;
        self->_retryCounter = retryCounter;

        self->_error        = 0;
        self->_handled      = NO;
        self->_urlChanged   = NO;
    }
    return self;
}

- (void)setHandled:(BOOL)handled
{
    _handled = handled;
}

- (BOOL)isHandled
{
    return _handled;
}

- (BOOL)isUrlChanged
{
    return _urlChanged;
}

- (NSString *)url
{
    return _url;
}

- (void)setUrl:(NSString *)url
{
    assert(url);

    _handled = YES;

    if (![self.url isEqualToString:url]) {
        _urlChanged = YES;
        _url = url;
    }
}

@end
