//
//  MRRenderViewAuxProxy.h
//  AuraPlayer
//
//  Created by debugly on 2023/4/6.
//  Copyright © 2023 FlexPlayer Mac. All rights reserved.
//

#import <FlexPlayer/FLVideoRenderingProtocol.h>

NS_ASSUME_NONNULL_BEGIN

@interface MRRenderViewAuxProxy : NSView <FLVideoOutputProtocol>

- (void)addRenderView:(NSView<FLVideoRenderingProtocol> *)view;
- (void)removeRenderView:(NSView<FLVideoRenderingProtocol> *)view;

@end

NS_ASSUME_NONNULL_END
