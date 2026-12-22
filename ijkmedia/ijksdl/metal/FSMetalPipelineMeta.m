//
//  FLMetalPipelineMeta.m
//  FlexPlayer
//
//  Created by debugly on 2023/6/26.
//

#import "FLMetalPipelineMeta.h"
#import "ijk_vout_common.h"
#include "../ijksdl_log.h"

@implementation FLMetalPipelineMeta

+ (FLMetalPipelineMeta *)createWithCVPixelbuffer:(CVPixelBufferRef)pixelBuffer
{
    NSString* shaderName;
    
    BOOL needConvertColor = YES;
    int plane = CVPixelBufferIsPlanar(pixelBuffer) ? (int)CVPixelBufferGetPlaneCount(pixelBuffer) : 1;
    if (plane == 3) {
        /*
         cv_format == kCVPixelFormatType_420YpCbCr8Planar ||
         cv_format == kCVPixelFormatType_420YpCbCr8PlanarFullRange
         */
        shaderName = @"yuv420pFragmentShader";
    } else if (plane == 2) {
        /*
         cv_format == kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange ||
         cv_format == kCVPixelFormatType_420YpCbCr8BiPlanarFullRange  ||
         cv_format == kCVPixelFormatType_420YpCbCr10BiPlanarVideoRange||
         cv_format == kCVPixelFormatType_420YpCbCr10BiPlanarFullRange ||
         cv_format == kCVPixelFormatType_422YpCbCr10BiPlanarVideoRange||
         cv_format == kCVPixelFormatType_422YpCbCr10BiPlanarFullRange ||
         cv_format == kCVPixelFormatType_444YpCbCr10BiPlanarVideoRange||
         cv_format == kCVPixelFormatType_444YpCbCr10BiPlanarFullRange ||
         cv_format == kCVPixelFormatType_422YpCbCr16BiPlanarVideoRange||
         cv_format == kCVPixelFormatType_444YpCbCr16BiPlanarVideoRange
         */
        shaderName = @"nv12FragmentShader";
    } else if (plane == 1) {
        OSType cv_format = CVPixelBufferGetPixelFormatType(pixelBuffer);
        if (cv_format == kCVPixelFormatType_32BGRA) {
            needConvertColor = NO;
            shaderName = @"bgraFragmentShader";
        } else if (cv_format == kCVPixelFormatType_32ARGB) {
            needConvertColor = NO;
            shaderName = @"argbFragmentShader";
        } else if (cv_format == kCVPixelFormatType_4444AYpCbCr16) {
            needConvertColor = YES;
            shaderName = @"ayuvFragmentShader";
        }
    #if TARGET_OS_OSX
        else if (cv_format == kCVPixelFormatType_422YpCbCr8) {
            shaderName = @"uyvy422FragmentShader";
        } else if (cv_format == kCVPixelFormatType_422YpCbCr8_yuvs ||
                   cv_format == kCVPixelFormatType_422YpCbCr8FullRange) {
            shaderName = @"uyvy422FragmentShader";
        }
    #endif
    } else {
        //wtf?
        OSType cv_format = CVPixelBufferGetPixelFormatType(pixelBuffer);
        ALOGE("create render failed,unsupported plane count:%d,unknown format:%4s\n",plane,(char *)&cv_format);
        return nil;
    }

    FLYUV2RGBColorMatrixType colorMatrixType = FLYUV2RGBColorMatrixNone;
    if (needConvertColor) {
        CFStringRef colorMatrix = FLMetalCopyBufferAttachment(pixelBuffer, kCVImageBufferYCbCrMatrixKey);
        if (colorMatrix) {
            if (CFStringCompare(colorMatrix, kCVImageBufferYCbCrMatrix_ITU_R_709_2, 0) == kCFCompareEqualTo) {
                colorMatrixType = FLYUV2RGBColorMatrixBT709;
            } else if (CFStringCompare(colorMatrix, kCVImageBufferYCbCrMatrix_ITU_R_601_4, 0) == kCFCompareEqualTo) {
                colorMatrixType = FLYUV2RGBColorMatrixBT601;
            } else if (CFStringCompare(colorMatrix, kCVImageBufferYCbCrMatrix_ITU_R_2020, 0) == kCFCompareEqualTo) {
                colorMatrixType = FLYUV2RGBColorMatrixBT2020;
            }
            CFRelease(colorMatrix);
        }
        if (colorMatrixType == FLYUV2RGBColorMatrixNone) {
            colorMatrixType = FLYUV2RGBColorMatrixBT709;
        }
    }
    
    BOOL fullRange = NO;
    OSType cv_format = CVPixelBufferGetPixelFormatType(pixelBuffer);
    
    //full color range
    if (kCVPixelFormatType_420YpCbCr8BiPlanarFullRange == cv_format ||
        kCVPixelFormatType_420YpCbCr8PlanarFullRange == cv_format ||
        kCVPixelFormatType_422YpCbCr8FullRange == cv_format ||
        kCVPixelFormatType_420YpCbCr10BiPlanarFullRange == cv_format ||
        kCVPixelFormatType_422YpCbCr10BiPlanarFullRange == cv_format ||
        kCVPixelFormatType_444YpCbCr10BiPlanarFullRange == cv_format) {
        fullRange = YES;
    }
    
    FLMetalPipelineMeta *meta = [FLMetalPipelineMeta new];
    meta.fragmentName = shaderName;
    meta.fullRange = fullRange;
    meta.convertMatrixType = colorMatrixType;
    //HDR color space.
    if (colorMatrixType == FLYUV2RGBColorMatrixBT2020) {
        meta.hdrContent = YES;
        
        FLColorTransferFunc tf;
        CFStringRef transferFunction = FLMetalCopyBufferAttachment(pixelBuffer, kCVImageBufferTransferFunctionKey);
        if (transferFunction) {
            if (CFStringCompare(transferFunction, FL_TransferFunction_ITU_R_2100_HLG, 0) == kCFCompareEqualTo) {
                tf = FLColorTransferFuncHLG;
            } else if (CFStringCompare(transferFunction, FL_TransferFunction_SMPTE_ST_2084_PQ, 0) == kCFCompareEqualTo || CFStringCompare(transferFunction, FL_TransferFunction_SMPTE_ST_428_1, 0) == kCFCompareEqualTo) {
                tf = FLColorTransferFuncPQ;
            } else {
                tf = FLColorTransferFuncLINEAR;
            }
            CFRelease(transferFunction);
        } else {
            tf = FLColorTransferFuncLINEAR;
        }
        
        meta.transferFunc = tf;
    }
    return meta;
}

+ (BOOL)isHDRContentWithPixelBuffer:(CVPixelBufferRef)pixelBuffer
{
    if (!pixelBuffer) { return NO; }
    CFStringRef colorMatrix = FLMetalCopyBufferAttachment(pixelBuffer, kCVImageBufferYCbCrMatrixKey);
    if (!colorMatrix) { return NO; }
    BOOL isHDR = CFStringCompare(colorMatrix, kCVImageBufferYCbCrMatrix_ITU_R_2020, 0) == kCFCompareEqualTo;
    CFRelease(colorMatrix);
    return isHDR;
}

- (NSString *)description:(BOOL)displayHDR
{
    NSString *matrix = [@[@"None",@"BT601",@"BT709",@"BT2020"] objectAtIndex:self.convertMatrixType];
    if (self.hdrContent) {
        if (displayHDR) {
            return [NSString stringWithFormat:@"%@,hdr dispaly,fullRange:%d",self.fragmentName,self.fullRange];
        } else {
            NSString *tf = [@[@"LINEAR",@"PQ",@"HLG"] objectAtIndex:self.transferFunc];
            return [NSString stringWithFormat:@"%@,hdr tone mapping,fullRange:%d,matrix:%@,transfer:%@",self.fragmentName,self.fullRange,matrix,tf];
        }
    } else {
        return [NSString stringWithFormat:@"%@,sdr, fullRange:%d,matrix:%@",self.fragmentName,self.fullRange,matrix];
    }
}

- (BOOL)metaMatchedCVPixelbuffer:(CVPixelBufferRef)pixelBuffer
{
    return [self isEqualTo:[FLMetalPipelineMeta createWithCVPixelbuffer:pixelBuffer]];
}

- (BOOL)isEqualTo:(id)object
{
    FLMetalPipelineMeta *meta = object;
    if (![object isKindOfClass:[FLMetalPipelineMeta class]]) {
        return NO;
    }
    if (self.transferFunc != meta.transferFunc) {
        return NO;
    }
    if (self.fragmentName != meta.fragmentName) {
        return NO;
    }
    if (self.fullRange != meta.fullRange) {
        return NO;
    }
    if (self.hdrContent != meta.hdrContent) {
        return NO;
    }
    if (self.convertMatrixType != meta.convertMatrixType) {
        return NO;
    }
    return YES;
}

@end
