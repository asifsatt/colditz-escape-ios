//
//  ControlsView.h
//  Colditz Escape for iOS
//
//  Part of Colditz Escape, copyright (C) 2008-2025 Aperture Software and contributors.
//  Free software under the GNU General Public License, version 3 or later.
//

#import <UIKit/UIKit.h>
#import "colditz_embed.h"

/// The touch controls: a floating stick on the left, buttons on the right, prisoners at the top.
@interface ControlsView : UIView
/// Where the game picture is, in this view's coordinates.
@property (nonatomic) CGRect pictureRect;
/// Hide the controls, for instance when a game controller is in use. Taps on the picture still work.
@property (nonatomic) BOOL controlsHidden;
/// Called whenever the player touches the screen.
@property (nonatomic, copy) void (^onTouch)(void);
- (void)updateWithStatus:(const ce_status*)status;
/// Let go of everything.
- (void)releaseAll;
@end

/// Cream on dark, to go with the game's parchment corners.
UIColor* CreamColor(CGFloat alpha);
UIColor* InkColor(CGFloat alpha);
