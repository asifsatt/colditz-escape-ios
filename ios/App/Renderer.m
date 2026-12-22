//
//  Renderer.m
//  Colditz Escape for iOS
//
//  Part of Colditz Escape, copyright (C) 2008-2025 Aperture Software and contributors.
//  Free software under the GNU General Public License, version 3 or later.
//

#import "Renderer.h"

enum { kFramesInFlight = 3 };

@implementation Renderer
{
    id<MTLCommandQueue> _queue;
    id<MTLRenderPipelineState> _pipelines[CE_SCALE_5XBR + 1];
    id<MTLTexture> _textures[kFramesInFlight];
    dispatch_semaphore_t _available;
    NSUInteger _current;
    uint32_t _pixels[CE_WIDTH*CE_HEIGHT];
}

- (instancetype)initWithView:(MTKView*)view
{
    if ((self = [super init]))
    {
        static NSString* const names[] = { @"sharpFragment", @"smoothFragment", @"xbrFragment" };
        id<MTLDevice> device = view.device;
        id<MTLLibrary> library = [device newDefaultLibrary];
        NSError* error = nil;

        _queue = [device newCommandQueue];
        _available = dispatch_semaphore_create(kFramesInFlight);
        for (int i = 0; i <= CE_SCALE_5XBR; i++)
        {
            MTLRenderPipelineDescriptor* d = [[MTLRenderPipelineDescriptor alloc] init];
            d.vertexFunction = [library newFunctionWithName:@"pictureVertex"];
            d.fragmentFunction = [library newFunctionWithName:names[i]];
            d.colorAttachments[0].pixelFormat = view.colorPixelFormat;
            _pipelines[i] = [device newRenderPipelineStateWithDescriptor:d error:&error];
            if (_pipelines[i] == nil)
                NSLog(@"Could not create pipeline %@: %@", names[i], error);
        }

        MTLTextureDescriptor* t = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
                                                                                     width:CE_WIDTH height:CE_HEIGHT mipmapped:NO];
        t.usage = MTLTextureUsageShaderRead;
        t.storageMode = MTLStorageModeShared;
        for (int i = 0; i < kFramesInFlight; i++)
            _textures[i] = [device newTextureWithDescriptor:t];
        view.delegate = self;
    }
    return self;
}

- (void)updatePicture:(const uint32_t*)pixels
{
    memcpy(_pixels, pixels, sizeof(_pixels));
}

- (void)mtkView:(MTKView*)view drawableSizeWillChange:(CGSize)size
{
}

- (void)drawInMTKView:(MTKView*)view
{
    id<MTLRenderPipelineState> pipeline = _pipelines[self.scale] ?: _pipelines[CE_SCALE_SHARP];
    MTLRenderPassDescriptor* pass = view.currentRenderPassDescriptor;
    id<CAMetalDrawable> drawable = view.currentDrawable;
    if (pipeline == nil || pass == nil || drawable == nil || CGRectIsEmpty(self.pictureRect))
        return;

    // The GPU may still be reading the textures of the previous pictures
    dispatch_semaphore_wait(_available, DISPATCH_TIME_FOREVER);
    dispatch_semaphore_t available = _available;
    _current = (_current + 1) % kFramesInFlight;
    id<MTLTexture> texture = _textures[_current];
    [texture replaceRegion:MTLRegionMake2D(0, 0, CE_WIDTH, CE_HEIGHT) mipmapLevel:0
                 withBytes:_pixels bytesPerRow:CE_WIDTH*4];

    CGFloat k = view.drawableSize.width / view.bounds.size.width;
    CGRect r = self.pictureRect;
    float size[2] = { (float)round(r.size.width*k), (float)round(r.size.height*k) };
    MTLViewport viewport = { round(r.origin.x*k), round(r.origin.y*k), size[0], size[1], 0.0, 1.0 };

    id<MTLCommandBuffer> commands = [_queue commandBuffer];
    [commands addCompletedHandler:^(id<MTLCommandBuffer> buffer) { dispatch_semaphore_signal(available); }];
    id<MTLRenderCommandEncoder> encoder = [commands renderCommandEncoderWithDescriptor:pass];
    [encoder setRenderPipelineState:pipeline];
    [encoder setViewport:viewport];
    [encoder setFragmentTexture:texture atIndex:0];
    [encoder setFragmentBytes:size length:sizeof(size) atIndex:0];
    [encoder drawPrimitives:MTLPrimitiveTypeTriangleStrip vertexStart:0 vertexCount:4];
    [encoder endEncoding];
    [commands presentDrawable:drawable];
    [commands commit];
}

@end
