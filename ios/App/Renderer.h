//
//  Renderer.h
//  Colditz Escape for iOS
//
//  Part of Colditz Escape, copyright (C) 2008-2025 Aperture Software and contributors.
//  Free software under the GNU General Public License, version 3 or later.
//

#import <MetalKit/MetalKit.h>
#import "colditz_embed.h"

/// Scales the engine's 480x272 picture to the screen.
@interface Renderer : NSObject <MTKViewDelegate>
- (instancetype)initWithView:(MTKView*)view;
/// Where to draw the picture, in the view's points.
@property (nonatomic) CGRect pictureRect;
@property (nonatomic) ce_scale scale;
/// Call when the engine has a new picture, then draw the view.
- (void)updatePicture:(const uint32_t*)pixels;
@end
