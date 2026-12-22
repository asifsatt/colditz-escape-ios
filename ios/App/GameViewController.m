//
//  GameViewController.m
//  Colditz Escape for iOS
//
//  Part of Colditz Escape, copyright (C) 2008-2025 Aperture Software and contributors.
//  Free software under the GNU General Public License, version 3 or later.
//

#import "GameViewController.h"
#import <MetalKit/MetalKit.h>
#import <GameController/GameController.h>
#import "AudioOutput.h"
#import "ControlsView.h"
#import "HelpViewController.h"
#import "Renderer.h"
#import "colditz_embed.h"

@implementation GameViewController
{
    MTKView* _metalView;
    Renderer* _renderer;
    ControlsView* _controls;
    AudioOutput* _audio;
    CADisplayLink* _link;
    CFTimeInterval _lastTime;
    ce_status _status;
    BOOL _started;
    BOOL _pauseOnReturn;

    UIStackView* _titleButtons;
    UIButton* _continueButton;
    UINotificationFeedbackGenerator* _alarm;
    BOOL _arrow[4];             // left, right, up, down
}

#pragma mark Set up

- (void)viewDidLoad
{
    [super viewDidLoad];
    self.view.backgroundColor = UIColor.blackColor;

    id<MTLDevice> device = MTLCreateSystemDefaultDevice();
    _metalView = [[MTKView alloc] initWithFrame:self.view.bounds device:device];
    _metalView.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    _metalView.colorPixelFormat = MTLPixelFormatBGRA8Unorm;
    _metalView.clearColor = MTLClearColorMake(0.0, 0.0, 0.0, 1.0);
    _metalView.paused = YES;                    // we draw when the engine has something new
    _metalView.enableSetNeedsDisplay = NO;
    _metalView.userInteractionEnabled = NO;
    [self.view addSubview:_metalView];
    _renderer = [[Renderer alloc] initWithView:_metalView];

    _controls = [[ControlsView alloc] initWithFrame:self.view.bounds];
    _controls.autoresizingMask = _metalView.autoresizingMask;
    [self.view addSubview:_controls];
    __weak GameViewController* weakSelf = self;
    _controls.onTouch = ^{ [weakSelf playerTouchedScreen]; };

    _audio = [[AudioOutput alloc] init];
    _alarm = [[UINotificationFeedbackGenerator alloc] init];
    [self buildTitleButtons];

    NSString* data = [NSBundle.mainBundle.resourcePath stringByAppendingPathComponent:@"Colditz Escape"];
    NSString* documents = NSSearchPathForDirectoriesInDomains(NSDocumentDirectory, NSUserDomainMask, YES).firstObject;
    _started = ce_init(data.fileSystemRepresentation, documents.fileSystemRepresentation, arc4random() & 0x7FFFFFFF);
    if (!_started)
        [self showEngineError];

    NSNotificationCenter* center = NSNotificationCenter.defaultCenter;
    [center addObserver:self selector:@selector(controllerConnected:) name:GCControllerDidConnectNotification object:nil];
    [center addObserver:self selector:@selector(controllerDisconnected:) name:GCControllerDidDisconnectNotification object:nil];
    for (GCController* c in GCController.controllers)
        [self setUpController:c];

    _link = [CADisplayLink displayLinkWithTarget:self selector:@selector(tick:)];
    _link.preferredFrameRateRange = CAFrameRateRangeMake(30.0, 60.0, 60.0);     // the game moves 60 times per second
    _link.paused = YES;
    [_link addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
}

- (UIButton*)titleButton:(NSString*)title prominent:(BOOL)prominent action:(SEL)action
{
    UIButtonConfiguration* c = [UIButtonConfiguration filledButtonConfiguration];
    c.title = title;
    c.baseBackgroundColor = prominent ? CreamColor(1.0) : InkColor(0.8);
    c.baseForegroundColor = prominent ? InkColor(1.0) : CreamColor(1.0);
    c.cornerStyle = UIButtonConfigurationCornerStyleCapsule;
    c.contentInsets = NSDirectionalEdgeInsetsMake(11.0, 22.0, 11.0, 22.0);
    UIButton* b = [UIButton buttonWithConfiguration:c primaryAction:nil];
    [b addTarget:self action:action forControlEvents:UIControlEventTouchUpInside];
    return b;
}

- (void)buildTitleButtons
{
    _continueButton = [self titleButton:@"Continue" prominent:YES action:@selector(continueGame)];
    UIButton* start = [self titleButton:@"New game" prominent:NO action:@selector(newGame)];
    UIButton* help = [self titleButton:@"How to play" prominent:NO action:@selector(showHelp)];
    _titleButtons = [[UIStackView alloc] initWithArrangedSubviews:@[ _continueButton, start, help ]];
    _titleButtons.spacing = 14.0;
    _titleButtons.translatesAutoresizingMaskIntoConstraints = NO;
    _titleButtons.hidden = YES;
    [self.view addSubview:_titleButtons];
    [NSLayoutConstraint activateConstraints:@[
        [_titleButtons.centerXAnchor constraintEqualToAnchor:self.view.centerXAnchor],
        [_titleButtons.bottomAnchor constraintEqualToAnchor:self.view.safeAreaLayoutGuide.bottomAnchor constant:-6.0] ]];
}

- (void)showEngineError
{
    const char* reason = ce_error();
    UILabel* label = [[UILabel alloc] initWithFrame:CGRectInset(self.view.bounds, 40.0, 40.0)];
    label.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    label.numberOfLines = 0;
    label.textAlignment = NSTextAlignmentCenter;
    label.textColor = UIColor.whiteColor;
    label.backgroundColor = UIColor.blackColor;
    label.text = [NSString stringWithFormat:@"%s\n\nClose the app and open it again. Your saved games are safe.",
        reason ? reason : "The game could not be started."];
    [self.view addSubview:label];
    _titleButtons.hidden = YES;
    _controls.hidden = YES;
}

- (void)viewDidLayoutSubviews
{
    [super viewDidLayoutSubviews];
    CGSize size = self.view.bounds.size;
    CGFloat k = MIN(size.width/CE_WIDTH, size.height/CE_HEIGHT);
    CGSize picture = CGSizeMake(round(CE_WIDTH*k), round(CE_HEIGHT*k));
    CGFloat spare = size.height - picture.height;
    // On an iPad, keep the picture up so that the controls get the space below
    CGFloat y = (spare > 80.0) ? MIN(spare/2.0, self.view.safeAreaInsets.top + 56.0) : spare/2.0;
    CGRect r = CGRectMake(round((size.width - picture.width)/2.0), round(y), picture.width, picture.height);
    _renderer.pictureRect = r;
    _controls.pictureRect = r;
    if (_started)
        [_metalView draw];
}

- (BOOL)prefersStatusBarHidden { return YES; }
- (UIRectEdge)preferredScreenEdgesDeferringSystemGestures { return UIRectEdgeAll; }
- (UIInterfaceOrientationMask)supportedInterfaceOrientations { return UIInterfaceOrientationMaskLandscape; }
- (BOOL)canBecomeFirstResponder { return YES; }

- (void)viewDidAppear:(BOOL)animated
{
    [super viewDidAppear:animated];
    [self becomeFirstResponder];                // for hardware keyboards
}

#pragma mark Running

- (void)resume
{
    if (!_started)
        return;
    _lastTime = 0.0;
    _link.paused = NO;
    [_audio start];
    if (_pauseOnReturn && _status.phase == CE_PHASE_PLAYING)
        [self press:CE_BUTTON_PAUSE];           // give the player a moment to look around
    _pauseOnReturn = NO;
}

- (void)suspend
{
    if (!_started)
        return;
    _link.paused = YES;
    [_audio stop];
    [_controls releaseAll];
    memset(_arrow, 0, sizeof(_arrow));
    ce_autosave();                              // iOS may close us without further notice
}

- (void)didEnterBackground
{
    _pauseOnReturn = YES;
}

- (void)tick:(CADisplayLink*)link
{
    CFTimeInterval now = link.targetTimestamp;
    CFTimeInterval elapsed = (_lastTime > 0.0) ? now - _lastTime : link.duration;
    _lastTime = now;

    if (ce_advance(elapsed))
    {
        _renderer.scale = ce_scale_mode();
        [_renderer updatePicture:ce_frame()];
        [_metalView draw];
    }
    if (ce_error() != NULL)
    {
        _started = NO;
        _link.paused = YES;
        [_audio stop];
        [self showEngineError];
        return;
    }
    [self statusChanged];
}

- (void)statusChanged
{
    ce_status s;
    ce_get_status(&s);
    [_controls updateWithStatus:&s];

    if (s.phase == CE_PHASE_PLAYING && ce_haptics_enabled())
        for (int i = 0; i < CE_PRISONERS; i++)
        {
            if (s.shot[i] && !_status.shot[i])
                [_alarm notificationOccurred:UINotificationFeedbackTypeError];
            else if (s.pursued[i] && !_status.pursued[i])
                [_alarm notificationOccurred:UINotificationFeedbackTypeWarning];
        }
    BOOL title = (s.phase == CE_PHASE_TITLE);
    if (_titleButtons.hidden == title)
    {
        _titleButtons.hidden = !title;
        _continueButton.hidden = !ce_can_continue();
    }
    if (s.phase != _status.phase)
        UIApplication.sharedApplication.idleTimerDisabled = (s.phase == CE_PHASE_PLAYING);
    _status = s;
}

- (void)press:(ce_button)button
{
    ce_set_button(button, true);
    ce_set_button(button, false);
}

#pragma mark Title screen

- (void)continueGame
{
    if (!ce_continue())
        _continueButton.hidden = YES;
}

- (void)newGame
{
    if (!ce_can_continue())
    {
        ce_new_game();
        return;
    }
    UIAlertController* alert = [UIAlertController alertControllerWithTitle:@"Start a new game?"
        message:@"This replaces the game you can continue. Games saved from the menu are kept."
        preferredStyle:UIAlertControllerStyleAlert];
    [alert addAction:[UIAlertAction actionWithTitle:@"Cancel" style:UIAlertActionStyleCancel handler:nil]];
    [alert addAction:[UIAlertAction actionWithTitle:@"New game" style:UIAlertActionStyleDestructive
        handler:^(UIAlertAction* action) { ce_new_game(); }]];
    [self presentViewController:alert animated:YES completion:nil];
}

- (void)showHelp
{
    UINavigationController* nav = [[UINavigationController alloc] initWithRootViewController:[[HelpViewController alloc] init]];
    [self presentViewController:nav animated:YES completion:nil];
}

- (void)playerTouchedScreen
{
    _controls.controlsHidden = NO;              // back from a game controller
}

#pragma mark Game controllers

- (void)controllerConnected:(NSNotification*)note { [self setUpController:note.object]; }

- (void)controllerDisconnected:(NSNotification*)note
{
    ce_release_all();
    _controls.controlsHidden = NO;
    if (_status.phase == CE_PHASE_PLAYING)
        [self press:CE_BUTTON_PAUSE];
}

- (void)bind:(GCControllerButtonInput*)input to:(ce_button)button
{
    __weak GameViewController* weakSelf = self;
    input.pressedChangedHandler = ^(GCControllerButtonInput* b, float value, BOOL pressed)
    {
        [weakSelf controllerButton:button pressed:pressed];
    };
}

- (void)controllerButton:(ce_button)button pressed:(BOOL)pressed
{
    _controls.controlsHidden = YES;
    if (_status.phase == CE_PHASE_TITLE)
    {
        if (pressed && button == CE_BUTTON_ACTION && self.presentedViewController == nil && !(ce_can_continue() && ce_continue()))
            ce_new_game();
        return;
    }
    ce_set_button(button, pressed);
}

- (void)setUpController:(GCController*)controller
{
    GCExtendedGamepad* pad = controller.extendedGamepad;
    if (pad == nil)
        return;
    controller.handlerQueue = dispatch_get_main_queue();
    // Same layout as the desktop version
    [self bind:pad.buttonA to:CE_BUTTON_ACTION];
    [self bind:pad.buttonB to:CE_BUTTON_CANCEL];
    [self bind:pad.buttonX to:CE_BUTTON_SLEEP];
    [self bind:pad.leftShoulder to:CE_BUTTON_PRISONER_PREV];
    [self bind:pad.rightShoulder to:CE_BUTTON_PRISONER_NEXT];
    [self bind:pad.leftTrigger to:CE_BUTTON_STOOGE];
    [self bind:pad.rightTrigger to:CE_BUTTON_RUN];
    [self bind:pad.dpad.up to:CE_BUTTON_PICK_UP];
    [self bind:pad.dpad.down to:CE_BUTTON_DROP];
    [self bind:pad.dpad.left to:CE_BUTTON_ITEM_PREV];
    [self bind:pad.dpad.right to:CE_BUTTON_ITEM_NEXT];
    [self bind:pad.buttonMenu to:CE_BUTTON_MENU];
    if (pad.buttonOptions != nil)
        [self bind:pad.buttonOptions to:CE_BUTTON_PAUSE];

    __weak GameViewController* weakSelf = self;
    pad.leftThumbstick.valueChangedHandler = ^(GCControllerDirectionPad* stick, float x, float y)
    {
        [weakSelf controllerStickX:x y:-y];
    };
}

- (void)controllerStickX:(float)x y:(float)y
{
    if (fabsf(x) > 0.3f || fabsf(y) > 0.3f)
        _controls.controlsHidden = YES;
    ce_set_stick(x, y);
}

#pragma mark Hardware keyboard

- (BOOL)handleKey:(UIKey*)key down:(BOOL)down
{
    int arrow = -1;
    switch (key.keyCode)
    {
    case UIKeyboardHIDUsageKeyboardLeftArrow:     arrow = 0; break;
    case UIKeyboardHIDUsageKeyboardRightArrow:    arrow = 1; break;
    case UIKeyboardHIDUsageKeyboardUpArrow:       arrow = 2; break;
    case UIKeyboardHIDUsageKeyboardDownArrow:     arrow = 3; break;
    case UIKeyboardHIDUsageKeyboardReturnOrEnter:
    case UIKeyboardHIDUsageKeyboardSpacebar:      [self controllerButton:CE_BUTTON_ACTION pressed:down]; return YES;
    case UIKeyboardHIDUsageKeyboardEscape:        [self controllerButton:CE_BUTTON_MENU pressed:down]; return YES;
    case UIKeyboardHIDUsageKeyboardP:             [self controllerButton:CE_BUTTON_PAUSE pressed:down]; return YES;
    case UIKeyboardHIDUsageKeyboardR:             [self controllerButton:CE_BUTTON_RUN pressed:down]; return YES;
    case UIKeyboardHIDUsageKeyboardT:             [self controllerButton:CE_BUTTON_PICK_UP pressed:down]; return YES;
    case UIKeyboardHIDUsageKeyboardD:             [self controllerButton:CE_BUTTON_DROP pressed:down]; return YES;
    case UIKeyboardHIDUsageKeyboardQ:             [self controllerButton:CE_BUTTON_ITEM_PREV pressed:down]; return YES;
    case UIKeyboardHIDUsageKeyboardE:             [self controllerButton:CE_BUTTON_ITEM_NEXT pressed:down]; return YES;
    case UIKeyboardHIDUsageKeyboardL:             [self controllerButton:CE_BUTTON_STOOGE pressed:down]; return YES;
    case UIKeyboardHIDUsageKeyboardS:             [self controllerButton:CE_BUTTON_SLEEP pressed:down]; return YES;
    case UIKeyboardHIDUsageKeyboard1:             [self controllerButton:CE_BUTTON_PRISONER_1 pressed:down]; return YES;
    case UIKeyboardHIDUsageKeyboard2:             [self controllerButton:CE_BUTTON_PRISONER_2 pressed:down]; return YES;
    case UIKeyboardHIDUsageKeyboard3:             [self controllerButton:CE_BUTTON_PRISONER_3 pressed:down]; return YES;
    case UIKeyboardHIDUsageKeyboard4:             [self controllerButton:CE_BUTTON_PRISONER_4 pressed:down]; return YES;
    default:                                      return NO;
    }

    if (_status.phase == CE_PHASE_MENU)
    {
        // The engine's menus use the same keys as taking and dropping items
        if (arrow >= 2)
            ce_set_button(arrow == 2 ? CE_BUTTON_PICK_UP : CE_BUTTON_DROP, down);
        return YES;
    }
    if (!down && arrow >= 2)
        ce_set_button(arrow == 2 ? CE_BUTTON_PICK_UP : CE_BUTTON_DROP, false);
    _arrow[arrow] = down;
    ce_set_stick((float)(_arrow[1] - _arrow[0]), (float)(_arrow[3] - _arrow[2]));
    return YES;
}

- (void)pressesBegan:(NSSet<UIPress*>*)presses withEvent:(UIPressesEvent*)event
{
    BOOL handled = NO;
    for (UIPress* p in presses)
        if (p.key != nil)
            handled |= [self handleKey:p.key down:YES];
    if (!handled)
        [super pressesBegan:presses withEvent:event];
}

- (void)releasePresses:(NSSet<UIPress*>*)presses
{
    for (UIPress* p in presses)
        if (p.key != nil)
            [self handleKey:p.key down:NO];
}

- (void)pressesEnded:(NSSet<UIPress*>*)presses withEvent:(UIPressesEvent*)event
{
    [self releasePresses:presses];
    [super pressesEnded:presses withEvent:event];
}

- (void)pressesCancelled:(NSSet<UIPress*>*)presses withEvent:(UIPressesEvent*)event
{
    [self releasePresses:presses];
    [super pressesCancelled:presses withEvent:event];
}

@end
