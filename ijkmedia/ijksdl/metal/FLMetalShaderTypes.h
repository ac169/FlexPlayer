//
//  FLMetalShaderTypes.h
//  FFmpegTutorial-macOS
//
//  Created by debugly on 2022/11/23.
//  Copyright © 2022 debugly's Awesome FFmpeg Tutorial. All rights reserved.
//

#import <simd/simd.h>
#import <TargetConditionals.h>

#ifndef USE_ARGUMENT_BUFFERS
  #if defined(__x86_64__) || defined(__x86_64) || (defined(TARGET_CPU_X86_64) && TARGET_CPU_X86_64)
    #define USE_ARGUMENT_BUFFERS 0  // Intel x86_64: 停用 Argument Buffer，走直绑模式避开 Tier 1 驱动 Bug
  #else
    #define USE_ARGUMENT_BUFFERS 1  // Apple Silicon (arm64) / iOS / tvOS 保持 Argument Buffer 高性能路径
  #endif
#endif

typedef enum FLYUV2RGBColorMatrixType
{
    FLYUV2RGBColorMatrixNone,
    FLYUV2RGBColorMatrixBT601,
    FLYUV2RGBColorMatrixBT709,
    FLYUV2RGBColorMatrixBT2020
} FLYUV2RGBColorMatrixType;

typedef enum FLColorTransferFunc
{
    FLColorTransferFuncLINEAR,
    FLColorTransferFuncPQ,
    FLColorTransferFuncHLG,
} FLColorTransferFunc;

// Buffer index values shared between shader and C code to ensure Metal shader buffer inputs
// match Metal API buffer set calls.
typedef enum FLVertexInputIndex
{
    FLVertexInputIndexVertices  = 0,
} FLVertexInputIndex;

//  This structure defines the layout of vertices sent to the vertex
//  shader. This header is shared between the .metal shader and C code, to guarantee that
//  the layout of the vertex array in the C code matches the layout that the .metal
//  vertex shader expects.

typedef struct
{
    vector_float2 position;
    vector_float2 textureCoordinate;
} FLVertex;

typedef struct
{
    FLVertex vertexes[4];
    matrix_float4x4 modelMatrix;
} FLVertexData;

typedef struct {
    matrix_float3x3 colorMatrix;
    vector_float3 offset;
    vector_float4 adjustment;
    FLColorTransferFunc transferFun;
    int hdrContent;  // 1 when the video content itself is HDR (PQ/HLG transfer function)
    // When 1, output linear light values for EDR/HDR display instead of tone-mapping to SDR.
    int hdrDisplay;
} FLConvertMatrix;

typedef enum FLFragmentBufferArguments
{
    FLFragmentTextureIndexTextureY,
    FLFragmentTextureIndexTextureU,
    FLFragmentTextureIndexTextureV,
    FLFragmentMatrixIndexConvert
} FLFragmentBufferArguments;

typedef enum FLFragmentBufferLocation
{
    FLFragmentBufferLocation0,
} FLFragmentBufferLocation;

struct SubtitlePaletteFragmentData
{
    uint32_t w;
    uint32_t h;
    uint32_t colors[256];
};

typedef struct mp_format {
    uint32_t cvpixfmt;
    int planes;
    uint32_t formats[3];
} mp_format;

FLConvertMatrix ijk_metal_create_color_matrix(FLYUV2RGBColorMatrixType matrixType, int fullRange);
