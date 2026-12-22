/*
 * FLMediaPlayback.h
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

#import <Foundation/Foundation.h>
#if TARGET_OS_IOS || TARGET_OS_TV
#import <UIKit/UIKit.h>
#else
#import <AppKit/AppKit.h>
typedef NSView UIView;
#endif
#import <FlexPlayer/FLVideoRenderingProtocol.h>
#import <FlexPlayer/ff_subtitle_preference.h>

typedef NS_ENUM(NSInteger, FlexPlayerPlaybackState) {
    FlexPlayerPlaybackStateStopped,
    FlexPlayerPlaybackStatePlaying,
    FlexPlayerPlaybackStatePaused,
    FlexPlayerPlaybackStateInterrupted,
    FlexPlayerPlaybackStateSeekingForward,
    FlexPlayerPlaybackStateSeekingBackward
};

typedef NS_ENUM(NSInteger, FlexPlayerPlaybackSchedule) {
    FlexPlayerPlaybackScheduleIdle = 0,
    FlexPlayerPlaybackScheduleInitialized,
    FlexPlayerPlaybackSchedulePreparing,
    FlexPlayerPlaybackSchedulePrepared,
    FlexPlayerPlaybackScheduleStarted,
    FlexPlayerPlaybackSchedulePaused,
    FlexPlayerPlaybackScheduleCompleted,
    FlexPlayerPlaybackScheduleStopped,
    FlexPlayerPlaybackScheduleError
};

typedef NS_OPTIONS(NSUInteger, FlexPlayerLoadState) {
    FlexPlayerLoadStateUnknown        = 0,
    FlexPlayerLoadStatePlayable       = 1 << 0,
    FlexPlayerLoadStatePlaythroughOK  = 1 << 1, // Playback will be automatically started in this state when shouldAutoplay is YES
    FlexPlayerLoadStateStalled        = 1 << 2, // Playback will be automatically paused in this state, if started
};

typedef NS_ENUM(NSInteger, FLFinishReason) {
    FLFinishReasonPlaybackEnded,
    FLFinishReasonPlaybackError,
    FLFinishReasonUserExited
};

typedef enum FLAudioChannel {
    FLAudioChannelStereo = 0,
    FLAudioChannelRight = 1,
    FLAudioChannelLeft = 2
} FLAudioChannel;

@protocol FLMediaPlayback;

#pragma mark FLMediaPlayback

@protocol FLMediaPlayback <NSObject>

- (NSURL *)contentURL __deprecated_msg("Use -content instead");
- (NSString *)content;
- (void)prepareToPlay;

- (void)play;
- (void)pause;
- (void)stop;
- (BOOL)isPlaying;
//async
- (void)shutdown;
//YES:sync,NO:async
- (void)shutdownSync:(BOOL)sync;
#if TARGET_OS_IOS || TARGET_OS_TV
/// Default NO. Pause before the app becomes inactive and resume when active again,
/// only if playback was requested before suspension. Keeps the same player and
/// playback position; manually paused playback stays paused. Call on the main thread.
- (void)autoResumeOnForeground:(BOOL)enabled;
#endif
//PS:外挂字幕，最多可挂载512个。
//挂载并激活字幕；本地网络均可
- (BOOL)loadThenActiveSubtitle:(NSURL*)url;
//仅挂载不激活字幕；本地网络均可
- (BOOL)loadSubtitleOnly:(NSURL*)url;
//批量挂载不激活字幕；本地网络均可
- (BOOL)loadSubtitlesOnly:(NSArray<NSURL*>*)urlArr;

// Full rendering controls require FLVideoRenderingProtocol conformance.
@property(nonatomic, readonly) UIView<FLVideoOutputProtocol> *view;
@property(nonatomic)            NSTimeInterval currentPlaybackTime;
//音频额外延迟，供用户调整
@property(nonatomic)            float currentAudioExtraDelay;
//字幕额外延迟，供用户调整
@property(nonatomic)            float currentSubtitleExtraDelay;
//单位：ms
@property(nonatomic, readonly)  NSTimeInterval duration;
//单位：s
@property(nonatomic, readonly)  NSTimeInterval playableDuration;
@property(nonatomic, readonly)  NSInteger bufferingProgress;

@property(nonatomic, readonly)  BOOL isPreparedToPlay;
@property(nonatomic, readonly)  FlexPlayerPlaybackState playbackState;
@property(nonatomic, readonly)  FlexPlayerPlaybackSchedule playbackSchedule;
@property(nonatomic, readonly)  FlexPlayerLoadState loadState;
@property(nonatomic, readonly) int isSeekBuffering;
@property(nonatomic, readonly) int isAudioSync;
@property(nonatomic, readonly) int isVideoSync;

@property(nonatomic, readonly) int64_t numberOfBytesTransferred;

@property(nonatomic, readonly) CGSize naturalSize;
@property(nonatomic, readonly) NSInteger videoZRotateDegrees;

@property(nonatomic) FLScalingMode scalingMode;
@property(nonatomic) BOOL shouldAutoplay;

@property (nonatomic) float playbackRate;
//from 0.0 to 1.0
@property (nonatomic) float playbackVolume;

@property (nonatomic) int playbackLoop;

#if TARGET_OS_IOS
- (UIImage *)thumbnailImageAtCurrentTime;
#endif

//subtitle preference
@property(nonatomic) FLSubtitlePreference subtitlePreference;
@property(nonatomic) int deinterlace;
//load spped (byte)
- (int64_t)currentDownloadSpeed;
//toggle videotoolbox_hwaccel decoder no need stop player
- (BOOL)switchVideoDecoder:(BOOL)hardware;

- (void)exchangeSelectedStream:(int)streamIdx;
// FL_VAL_TYPE__VIDEO, FL_VAL_TYPE__AUDIO, FL_VAL_TYPE__SUBTITLE
- (void)closeCurrentStream:(NSString *)streamType;
- (void)enableAccurateSeek:(BOOL)open;
- (void)stepToNextFrame;
- (FLAudioChannel)getAudioChanne;
- (void)setAudioChannel:(FLAudioChannel)config;
- (NSArray <NSString *> *)getInputFormatExtensions;
- (int)startFastRecord:(NSString *)filePath;
- (int)stopFastRecord;
- (int)startExactRecord:(NSString *)filePath;
- (int)stopExactRecord;
//get video - master diff
- (float)currentVMDiff;
#pragma mark Notifications

#ifdef __cplusplus
#define FL_EXTERN extern "C" __attribute__((visibility ("default")))
#else
#define FL_EXTERN extern __attribute__((visibility ("default")))
#endif

// -----------------------------------------------------------------------------
//  MPMediaPlayback.h

// Posted when the prepared state changes of an object conforming to the MPMediaPlayback protocol changes.
// This supersedes MPMoviePlayerContentPreloadDidFinishNotification.
FL_EXTERN NSString *const FlexPlayerIsPreparedToPlayNotification;

// -----------------------------------------------------------------------------
//  MPMoviePlayerController.h
//  Movie Player Notifications

// Posted when movie playback ends or a user exits playback.
FL_EXTERN NSString* const FlexPlayerDidFinishNotification;
FL_EXTERN NSString* const FlexPlayerDidFinishReasonUserInfoKey; // NSNumber (FLFinishReason)

// Posted when the playback state changes, either programatically or by the user.
FL_EXTERN NSString* const FlexPlayerPlaybackStateDidChangeNotification;

// Posted when the network load state changes.
FL_EXTERN NSString* const FlexPlayerLoadStateDidChangeNotification;

// Posted when the buffering changes.
FL_EXTERN NSString* const FlexPlayerBufferingDidChangeNotification;

// Posted when the current playback time changes.
FL_EXTERN NSString* const FlexPlayerCurrentPlaybackTimeDidChangeNotification;

// -----------------------------------------------------------------------------
// Movie Property Notifications

// Calling -prepareToPlay on the movie player will begin determining movie properties asynchronously.
// These notifications are posted when the associated movie property becomes available.
FL_EXTERN NSString* const FlexPlayerNaturalSizeAvailableNotification;

//video's z rotate degrees
FL_EXTERN NSString* const FlexPlayerZRotateAvailableNotification;
FL_EXTERN NSString* const FlexPlayerNoCodecFoundNotification;
// -----------------------------------------------------------------------------
//  Extend Notifications

FL_EXTERN NSString *const FlexPlayerVideoDecoderOpenNotification;
FL_EXTERN NSString *const FlexPlayerFirstVideoFrameRenderedNotification;
FL_EXTERN NSString *const FlexPlayerFirstAudioFrameRenderedNotification;
FL_EXTERN NSString *const FlexPlayerFirstAudioFrameDecodedNotification;
FL_EXTERN NSString *const FlexPlayerFirstVideoFrameDecodedNotification;
FL_EXTERN NSString *const FlexPlayerOpenInputNotification;
FL_EXTERN NSString *const FlexPlayerFindStreamInfoNotification;
FL_EXTERN NSString *const FlexPlayerComponentOpenNotification;

// Posted when the display's direct HDR support state changes.
FL_EXTERN NSString *const FlexPlayerDirectDisplayHDRSupporttedDidChangeNotification;
//FlexPlayerDirectDisplayHDRSupporttedDidChangeNotification's userInfo; value is BOOL (NSNumber).
FL_EXTERN NSString *const FlexPlayerDirectDisplayHDRSupporttedDidChangeUserInfoKey;

FL_EXTERN NSString *const FlexPlayerDidSeekCompleteNotification;
//FlexPlayerDidSeekCompleteNotification's userInfo
FL_EXTERN NSString *const FlexPlayerDidSeekCompleteTargetKey;
//FlexPlayerDidSeekCompleteNotification's userInfo
FL_EXTERN NSString *const FlexPlayerDidSeekCompleteErrorKey;

FL_EXTERN NSString *const FlexPlayerAccurateSeekCompleteNotification;
//FlexPlayerAccurateSeekCompleteNotification's userInfo
FL_EXTERN NSString *const FlexPlayerDidAccurateSeekCompleteCurPos;

FL_EXTERN NSString *const FlexPlayerSeekAudioStartNotification;
FL_EXTERN NSString *const FlexPlayerSeekVideoStartNotification;

FL_EXTERN NSString *const FlexPlayerSelectedStreamDidChangeNotification;
FL_EXTERN NSString *const FlexPlayerAfterSeekFirstVideoFrameDisplayNotification;

// Posted when the picture in picture state changes (started / stopped / failed to start).
// Only posted on iOS 15.0+/macOS 12.0+ when the render view supports picture in picture.
// userInfo: FlexPlayerPictureInPictureErrorUserInfoKey when starting failed.
FL_EXTERN NSString *const FlexPlayerPictureInPictureStateDidChangeNotification;
FL_EXTERN NSString *const FlexPlayerPictureInPictureErrorUserInfoKey;
//when received this fatal notifi,need stop player,otherwize read frame and play to end.
FL_EXTERN NSString *const FlexPlayerVideoDecoderFatalNotification; /*useinfo's code is decoder's err code.*/
FL_EXTERN NSString *const FlexPlayerRecvWarningNotification; /*warning notifi.*/
FL_EXTERN NSString *const FlexPlayerWarningReasonUserInfoKey; /*useinfo's key,value is int.*/
//select stream failed user info key
FL_EXTERN NSString *const FlexPlayerSelectingStreamIDUserInfoKey;
//pre selected stream user info key
FL_EXTERN NSString *const FlexPlayerPreSelectingStreamIDUserInfoKey;
//select stream failed err code key
FL_EXTERN NSString *const FlexPlayerSelectingStreamErrUserInfoKey;
//select stream failed.
FL_EXTERN NSString *const FlexPlayerSelectingStreamDidFailed;
//icy meta changed.
FL_EXTERN NSString *const FlexPlayerICYMetaChangedNotification;

@end

#pragma mark FLMediaUrlOpenDelegate

// Must equal to the defination in ijkavformat/ijkavformat.h
typedef NS_ENUM(NSInteger, FLMediaEvent) {

    // Notify Events
    FLMediaEvent_WillHttpOpen         = 1,       // attr: url
    FLMediaEvent_DidHttpOpen          = 2,       // attr: url, error, http_code
    FLMediaEvent_WillHttpSeek         = 3,       // attr: url, offset
    FLMediaEvent_DidHttpSeek          = 4,       // attr: url, offset, error, http_code
    // Control Message
    FLMediaCtrl_WillTcpOpen           = 0x20001, // FLMediaUrlOpenData: no args
    FLMediaCtrl_DidTcpOpen            = 0x20002, // FLMediaUrlOpenData: error, family, ip, port, fd
    FLMediaCtrl_WillHttpOpen          = 0x20003, // FLMediaUrlOpenData: url, segmentIndex, retryCounter
    FLMediaCtrl_WillLiveOpen          = 0x20005, // FLMediaUrlOpenData: url, retryCounter
    FLMediaCtrl_WillConcatSegmentOpen = 0x20007, // FLMediaUrlOpenData: url, segmentIndex, retryCounter
};

#define FLMediaEventAttrKey_url            @"url"
#define FLMediaEventAttrKey_host           @"host"
#define FLMediaEventAttrKey_error          @"error"
#define FLMediaEventAttrKey_time_of_event  @"time_of_event"
#define FLMediaEventAttrKey_http_code      @"http_code"
#define FLMediaEventAttrKey_offset         @"offset"
#define FLMediaEventAttrKey_file_size      @"file_size"

// event of FLMediaUrlOpenEvent_xxx
@interface FLMediaUrlOpenData: NSObject

- (id)initWithUrl:(NSString *)url
            event:(FLMediaEvent)event
     segmentIndex:(int)segmentIndex
     retryCounter:(int)retryCounter;

@property(nonatomic, readonly) FLMediaEvent event;
@property(nonatomic, readonly) int segmentIndex;
@property(nonatomic, readonly) int retryCounter;

@property(nonatomic, retain) NSString *url;
@property(nonatomic, assign) int fd;
@property(nonatomic, strong) NSString *msg;
@property(nonatomic) int error; // set a negative value to indicate an error has occured.
@property(nonatomic, getter=isHandled)    BOOL handled;     // auto set to YES if url changed
@property(nonatomic, getter=isUrlChanged) BOOL urlChanged;  // auto set to YES by url changed

@end

@protocol FLMediaUrlOpenDelegate <NSObject>

- (void)willOpenUrl:(FLMediaUrlOpenData*) urlOpenData;

@end

@protocol FLMediaNativeInvokeDelegate <NSObject>

- (int)invoke:(FLMediaEvent)event attributes:(NSDictionary *)attributes;

@end
