//
//  FLDisplayLinkWrapper.h
//  FlexPlayer
//
//  Created by debugly on 2026/03/31.
//  Copyright © 2026 FlexPlayer. All rights reserved.
//

#import <Foundation/Foundation.h>

#if TARGET_OS_OSX
#import <AppKit/NSView.h>
#endif

NS_ASSUME_NONNULL_BEGIN

typedef void (^FLDisplayLinkCallback)(CFTimeInterval timestamp);

@interface FLDisplayLinkWrapper : NSObject

@property (nonatomic, copy, readonly) FLDisplayLinkCallback callback;
@property (nonatomic, assign, getter=isPaused) BOOL paused;

- (instancetype)initWithCallback:(FLDisplayLinkCallback)callback;

#if TARGET_OS_OSX
- (void)updateWithWindow:(nullable NSWindow *)window;
#endif

- (void)start;
- (void)stop;
- (void)invalidate;

@end

NS_ASSUME_NONNULL_END
