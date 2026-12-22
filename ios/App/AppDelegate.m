//
//  AppDelegate.m
//  Colditz Escape for iOS
//
//  Part of Colditz Escape, copyright (C) 2008-2025 Aperture Software and contributors.
//  Free software under the GNU General Public License, version 3 or later.
//

#import "AppDelegate.h"
#import "GameViewController.h"

@implementation AppDelegate

- (BOOL)application:(UIApplication*)application didFinishLaunchingWithOptions:(NSDictionary*)options
{
    return YES;
}

@end

@implementation SceneDelegate
{
    GameViewController* _game;
}

- (void)scene:(UIScene*)scene willConnectToSession:(UISceneSession*)session options:(UISceneConnectionOptions*)options
{
    if (![scene isKindOfClass:[UIWindowScene class]])
        return;
    _game = [[GameViewController alloc] init];
    self.window = [[UIWindow alloc] initWithWindowScene:(UIWindowScene*)scene];
    self.window.backgroundColor = UIColor.blackColor;
    self.window.rootViewController = _game;
    [self.window makeKeyAndVisible];
}

- (void)sceneDidBecomeActive:(UIScene*)scene { [_game resume]; }
- (void)sceneWillResignActive:(UIScene*)scene { [_game suspend]; }
- (void)sceneDidEnterBackground:(UIScene*)scene { [_game didEnterBackground]; }

@end
