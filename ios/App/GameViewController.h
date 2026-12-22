//
//  GameViewController.h
//  Colditz Escape for iOS
//
//  Part of Colditz Escape, copyright (C) 2008-2025 Aperture Software and contributors.
//  Free software under the GNU General Public License, version 3 or later.
//

#import <UIKit/UIKit.h>

@interface GameViewController : UIViewController
- (void)resume;
- (void)suspend;
- (void)didEnterBackground;
@end
