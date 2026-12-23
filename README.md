<div align="center">

## FlexPlayer

[![FlexPlayer Version](https://img.shields.io/github/v/release/debugly/flexplayer?filter=%21Aura-%2A&sort=semver&color=green)](https://github.com/debugly/flexplayer/releases)
![iOS 12.0](https://img.shields.io/badge/iOS-12.0-blue)
![macOS 10.14](https://img.shields.io/badge/macOS-10.14-blue)
![tvOS 12.0](https://img.shields.io/badge/tvOS-12.0-blue)
![Android 5.0](https://img.shields.io/badge/Android-4.4-blue)
![GitHub License](https://img.shields.io/github/license/debugly/flexplayer)

</div>

## Why FlexPlayer

**FlexPlayer** is a cross-platform media player engine derived from [debugly/flexplayer](https://github.com/debugly/flexplayer) (`v1.1.3`) and [ijkplayer](https://github.com). While preserving upstream capabilities such as FFmpeg 8 decoding, ASS subtitle rendering, and 4K/HDR playback, this project focuses on **Android runtime resilience and legacy device compatibility**.

### Key Enhancements (Compared to Upstream v1.1.3)

- **Automatic Runtime MediaCodec Fallback**: Monitors hardware decoding at runtime (1500ms first-frame watchdog, consecutive `EAGAIN` deadlock detection, decode errors, and zero-copy display failures) and seamlessly reloads the video stream into FFmpeg software decoding without interrupting audio.
- **OpenGL ES 2 Rendering Backend**: Adds a complete OpenGL ES 2 renderer with YUV software upload and OES external texture support for devices lacking Vulkan or OpenGL ES 3.
- **Android 4.4 (API 19) Compatibility**: Lowers minimum Android API requirements to API 19 and fixes `SurfaceTexture` GL-thread creation on pre-Lollipop devices.

## Features

| Feature | Support                                                                                                                                                                                                                                     |
| --- |---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| FFmpeg | Based on FFmpeg 6.1.1 with hardware acceleration enabled and ongoing upgrades.                                                                                                                                                              |
| iOS | iOS 12 or later. The Xcode 27 configuration requires iOS 15 or later.                                                                                                                                                                       |
| macOS | macOS 10.14 or later. The Xcode 27 configuration requires macOS 12 or later.                                                                                                                                                                |
| tvOS | tvOS 12 or later. The Xcode 27 configuration requires tvOS 15 or later.                                                                                                                                                                     |
| Android | Android 4.4 (API 19) or later，supports 16 KB memory page sizes.                                                                                                                                                                             |
| Rendering backends | Metal on Apple platforms. Android uses Vulkan when available and falls back to OpenGL ES 3 / 2.                                                                                                                                             |
| Decoding and rendering | Supports 4K, HDR, AV1, and AVS3. Hardware decoding and HDR output depend on the platform and device. Supports switching between hardware and software decoding, video filters, deinterlacing with software decoding, and transparent video. |
| Subtitles and audio tracks | Supports embedded and external subtitles, including SRT, WebVTT, ASS, and bitmap formats such as PGS. Subtitle styling, subtitle delay, and audio delay are adjustable.                                                                     |
| Local and network playback | Plays local files, live and on-demand HLS, and streams over HTTP(S), RTSP, RTMP, and SMB. Plays Blu-ray ISO images and BDMV folders over the network.                                                                                       |
| Playback controls | Supports accurate seeking, looping, variable playback speed, and multiple player instances. Reports download speed, buffering progress, and first-frame decode and render timings.                                                          |
| Video and output | Supports scaling, rotation, mirroring, brightness and contrast adjustments, frame capture, recording, and real-time PCM output. Some APIs vary by platform.                                                                                 |

[Full feature list](doc/all-feature_en-US.md)

## Quick Start

### Integration Examples

#### Apple (Objective-C)

This example uses macOS.

```objc
#import <FlexPlayer/FlexPlayer.h>

FLOptions *options = [FLOptions optionsByDefault];
self.player = [[FlexPlayer alloc] initWithContent:url options:options];

NSView<FLVideoRenderingProtocol> *playerView = self.player.view;
playerView.frame = self.playerContainer.bounds;
playerView.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
[self.playerContainer addSubview:playerView];

self.player.shouldAutoplay = YES;
[self.player prepareToPlay];
```

#### Android (Java)

Once the `SurfaceView` surface is ready, set the media source and prepare the player asynchronously.

```java
FlexPlayer player = new FlexPlayer();
player.setOption(FlexPlayer.OPT_CATEGORY_PLAYER, "mediacodec", 1);
player.setDisplay(surfaceView.getHolder());
player.setDataSource(context, uri);
player.setOnPreparedListener(mp -> mp.start());
player.prepareAsync();
```

- [Full integration guide for iOS, macOS, and tvOS](doc/getting-started-apple_en-US.md)
- [Full integration guide for Android](doc/getting-started-android_en-US.md)
