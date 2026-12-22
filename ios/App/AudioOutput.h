//
//  AudioOutput.h
//  Colditz Escape for iOS
//
//  Part of Colditz Escape, copyright (C) 2008-2025 Aperture Software and contributors.
//  Free software under the GNU General Public License, version 3 or later.
//

#import <Foundation/Foundation.h>

/// Plays whatever the game engine mixes. Follows the silent switch, and mixes with other apps.
@interface AudioOutput : NSObject
- (void)start;
- (void)stop;
@end
