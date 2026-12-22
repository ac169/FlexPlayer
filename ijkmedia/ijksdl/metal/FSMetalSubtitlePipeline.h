//
//  FLMetalSubtitlePipeline.h
//  FlexPlayer
//
//  Created by debugly on 2022/12/23.
//

@import MetalKit;

NS_ASSUME_NONNULL_BEGIN

typedef enum : NSUInteger {
    FLMetalSubtitleOutFormatDIRECT,
    FLMetalSubtitleOutFormatSWAP_RB
} FLMetalSubtitleOutFormat;

typedef enum : NSUInteger {
    FLMetalSubtitleInFormatBRGA,
    FLMetalSubtitleInFormatA8,
} FLMetalSubtitleInFormat;

@interface FLMetalSubtitlePipeline : NSObject

- (instancetype)initWithDevice:(id<MTLDevice>)device
                      inFormat:(FLMetalSubtitleInFormat)inFormat
                     outFormat:(FLMetalSubtitleOutFormat)outFormat;

- (instancetype)initWithDevice:(id<MTLDevice>)device
                      inFormat:(FLMetalSubtitleInFormat)inFormat
                     outFormat:(FLMetalSubtitleOutFormat)outFormat
              colorPixelFormat:(MTLPixelFormat)colorPixelFormat;

- (BOOL)createRenderPipelineIfNeed;
- (void)updateSubtitleVertexIfNeed:(CGRect)rect;
- (void)drawTexture:(id)subTexture encoder:(id<MTLRenderCommandEncoder>)encoder;
- (void)drawTexture:(id)subTexture encoder:(id<MTLRenderCommandEncoder>)encoder colors:(void *)colors;

@end

NS_ASSUME_NONNULL_END
