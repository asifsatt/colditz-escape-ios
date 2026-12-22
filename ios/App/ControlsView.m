//
//  ControlsView.m
//  Colditz Escape for iOS
//
//  Part of Colditz Escape, copyright (C) 2008-2025 Aperture Software and contributors.
//  Free software under the GNU General Public License, version 3 or later.
//

#import "ControlsView.h"

static const CGFloat kStickRadius = 52.0;
static const CGFloat kStickThreshold = 8.0;     // a touch that moves less than this may be a tap
static const NSTimeInterval kTapDuration = 0.3;

UIColor* CreamColor(CGFloat alpha) { return [UIColor colorWithRed:0.93 green:0.88 blue:0.74 alpha:alpha]; }
UIColor* InkColor(CGFloat alpha)   { return [UIColor colorWithRed:0.07 green:0.07 blue:0.06 alpha:alpha]; }

#pragma mark - Button

@interface PadButton : UIControl
@property (nonatomic, readonly) ce_button button;
@property (nonatomic) CGFloat diameter;
@property (nonatomic) BOOL lit;
@property (nonatomic) BOOL alarmed;
- (instancetype)initWithButton:(ce_button)button title:(NSString*)title symbol:(NSString*)symbol diameter:(CGFloat)diameter;
- (void)setTitle:(NSString*)title symbol:(NSString*)symbol;
- (void)setSprite:(UIImage*)sprite title:(NSString*)title;
- (void)letGo;
@end

@implementation PadButton
{
    UIImageView* _icon;
    UILabel* _label;
    BOOL _isSprite;
    UIImpactFeedbackGenerator* _haptic;
}

- (instancetype)initWithButton:(ce_button)button title:(NSString*)title symbol:(NSString*)symbol diameter:(CGFloat)diameter
{
    if ((self = [super initWithFrame:CGRectMake(0, 0, diameter, diameter)]))
    {
        _button = button;
        _diameter = diameter;
        _icon = [[UIImageView alloc] init];
        _icon.contentMode = UIViewContentModeScaleAspectFit;
        _icon.tintColor = CreamColor(1.0);
        _label = [[UILabel alloc] init];
        _label.textAlignment = NSTextAlignmentCenter;
        _label.textColor = CreamColor(1.0);
        _label.adjustsFontSizeToFitWidth = YES;
        _label.minimumScaleFactor = 0.7;
        [self addSubview:_icon];
        [self addSubview:_label];
        _haptic = [[UIImpactFeedbackGenerator alloc] initWithStyle:UIImpactFeedbackStyleLight];
        self.isAccessibilityElement = YES;
        self.accessibilityTraits = UIAccessibilityTraitButton;
        [self setTitle:title symbol:symbol];
        [self refresh];
    }
    return self;
}

- (void)setTitle:(NSString*)title symbol:(NSString*)symbol
{
    _isSprite = NO;
    _icon.image = symbol ? [UIImage systemImageNamed:symbol] : nil;
    _label.text = title;
    self.accessibilityLabel = title;
    [self setNeedsLayout];
}

- (void)setSprite:(UIImage*)sprite title:(NSString*)title
{
    _isSprite = YES;
    _icon.image = sprite;
    _icon.layer.magnificationFilter = kCAFilterNearest;
    _label.text = title;
    [self setNeedsLayout];
}

- (void)setLit:(BOOL)lit
{
    if (lit == _lit)
        return;
    _lit = lit;
    [self refresh];
}

- (void)setAlarmed:(BOOL)alarmed
{
    if (alarmed == _alarmed)
        return;
    _alarmed = alarmed;
    [self refresh];
}

- (void)setHighlighted:(BOOL)highlighted
{
    [super setHighlighted:highlighted];
    [self refresh];
}

- (void)setEnabled:(BOOL)enabled
{
    if (enabled == self.enabled)
        return;
    [super setEnabled:enabled];
    [self refresh];
}

- (void)refresh
{
    BOOL strong = self.lit || self.highlighted;
    self.backgroundColor = strong ? CreamColor(self.highlighted ? 0.55 : 0.32) : InkColor(0.55);
    self.layer.borderColor = (self.alarmed ? UIColor.systemRedColor : CreamColor(strong ? 0.95 : 0.45)).CGColor;
    self.layer.borderWidth = self.alarmed ? 3.0 : self.lit ? 2.0 : 1.0;
    self.alpha = self.enabled ? 1.0 : 0.35;
}

- (void)layoutSubviews
{
    [super layoutSubviews];
    CGSize s = self.bounds.size;
    BOOL text = _label.text.length > 0;
    CGFloat icon = _isSprite ? s.height*0.80 : s.height*(text ? 0.36 : 0.46);
    CGFloat font = MAX(9.0, round(s.height*0.17));

    self.layer.cornerRadius = s.height/2.0;
    _label.font = [UIFont systemFontOfSize:font weight:UIFontWeightSemibold];
    _icon.frame = CGRectMake((s.width - icon)/2.0, text ? s.height*0.17 : (s.height - icon)/2.0, icon, _isSprite && text ? s.height*0.42 : icon);
    _label.frame = CGRectMake(4.0, s.height*0.60, s.width - 8.0, font + 3.0);
}

- (BOOL)pointInside:(CGPoint)point withEvent:(UIEvent*)event
{
    // Thumbs are imprecise
    return CGRectContainsPoint(CGRectInset(self.bounds, -4.0, -4.0), point);
}

- (BOOL)beginTrackingWithTouch:(UITouch*)touch withEvent:(UIEvent*)event
{
    if (ce_haptics_enabled())
        [_haptic impactOccurred];
    ce_set_button(self.button, true);
    return YES;
}

- (BOOL)continueTrackingWithTouch:(UITouch*)touch withEvent:(UIEvent*)event { return YES; }
- (void)endTrackingWithTouch:(UITouch*)touch withEvent:(UIEvent*)event { [self letGo]; }
- (void)cancelTrackingWithEvent:(UIEvent*)event { [self letGo]; }
- (void)letGo { ce_set_button(self.button, false); }

- (BOOL)accessibilityActivate
{
    ce_set_button(self.button, true);
    ce_set_button(self.button, false);
    return YES;
}

@end

#pragma mark - Pad

/// Lets touches between the buttons through.
@interface PadView : UIView
@end

@implementation PadView
- (UIView*)hitTest:(CGPoint)point withEvent:(UIEvent*)event
{
    UIView* hit = [super hitTest:point withEvent:event];
    return (hit == self) ? nil : hit;
}
@end

#pragma mark - Controls

@implementation ControlsView
{
    PadButton* _action;
    PadButton* _run;
    PadButton* _take;
    PadButton* _drop;
    PadButton* _item;
    PadButton* _lookout;
    PadButton* _sleep;
    PadButton* _menu;
    PadButton* _split;
    NSMutableArray<PadButton*>* _prisoners;
    UIView* _pad;               // holds everything that is only there while playing
    UIView* _stickBase;
    UIView* _stickKnob;

    UITouch* _stickTouch;
    CGPoint _stickOrigin;
    NSTimeInterval _stickStart;
    BOOL _stickMoved;
    NSMutableDictionary<NSNumber*, UIImage*>* _sprites;
    ce_status _status;
    BOOL _hasStatus;
}

- (instancetype)initWithFrame:(CGRect)frame
{
    if ((self = [super initWithFrame:frame]))
    {
        self.multipleTouchEnabled = YES;
        _sprites = [NSMutableDictionary dictionary];
        _pad = [[PadView alloc] init];
        [self addSubview:_pad];

        _stickBase = [self circleWithRadius:kStickRadius fill:InkColor(0.35) stroke:CreamColor(0.35)];
        _stickKnob = [self circleWithRadius:kStickRadius*0.45 fill:CreamColor(0.45) stroke:CreamColor(0.9)];

        _action  = [self addButton:CE_BUTTON_ACTION title:@"Use" symbol:@"hand.tap.fill" diameter:76.0];
        _run     = [self addButton:CE_BUTTON_RUN title:@"Run" symbol:@"hare.fill" diameter:56.0];
        _take    = [self addButton:CE_BUTTON_PICK_UP title:@"Take" symbol:@"arrow.up.to.line" diameter:56.0];
        _drop    = [self addButton:CE_BUTTON_DROP title:@"Drop" symbol:@"arrow.down.to.line" diameter:56.0];
        _item    = [self addButton:CE_BUTTON_ITEM_NEXT title:@"" symbol:nil diameter:64.0];
        _lookout = [self addButton:CE_BUTTON_STOOGE title:@"Lookout" symbol:@"eye.fill" diameter:52.0];
        _sleep   = [self addButton:CE_BUTTON_SLEEP title:@"Sleep" symbol:@"bed.double.fill" diameter:52.0];
        _menu    = [self addButton:CE_BUTTON_MENU title:nil symbol:@"line.3.horizontal" diameter:44.0];
        _split   = [self addButton:CE_BUTTON_PAUSE title:nil symbol:@"rectangle.split.2x2" diameter:44.0];
        _menu.accessibilityLabel = @"Menu";
        _split.accessibilityLabel = @"Pause and see all prisoners";

        _prisoners = [NSMutableArray array];
        NSArray<NSString*>* names = @[ @"British", @"French", @"American", @"Polish" ];
        for (int i = 0; i < CE_PRISONERS; i++)
        {
            PadButton* b = [self addButton:(ce_button)(CE_BUTTON_PRISONER_1 + i) title:nil symbol:nil diameter:44.0];
            b.accessibilityLabel = [names[i] stringByAppendingString:@" prisoner"];
            [_prisoners addObject:b];
        }
    }
    return self;
}

- (PadButton*)addButton:(ce_button)button title:(NSString*)title symbol:(NSString*)symbol diameter:(CGFloat)diameter
{
    PadButton* b = [[PadButton alloc] initWithButton:button title:title symbol:symbol diameter:diameter];
    [_pad addSubview:b];
    return b;
}

- (UIView*)circleWithRadius:(CGFloat)radius fill:(UIColor*)fill stroke:(UIColor*)stroke
{
    UIView* v = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 2*radius, 2*radius)];
    v.backgroundColor = fill;
    v.layer.cornerRadius = radius;
    v.layer.borderWidth = 1.0;
    v.layer.borderColor = stroke.CGColor;
    v.userInteractionEnabled = NO;
    v.hidden = YES;
    [_pad addSubview:v];
    return v;
}

#pragma mark Layout

- (void)place:(PadButton*)button atX:(CGFloat)x y:(CGFloat)y scale:(CGFloat)scale
{
    CGFloat d = button.diameter*scale;
    button.bounds = CGRectMake(0, 0, d, d);
    button.center = CGPointMake(x, y);
}

- (void)layoutSubviews
{
    [super layoutSubviews];
    CGSize size = self.bounds.size;
    UIEdgeInsets safe = self.safeAreaInsets;
    CGFloat k = (MIN(size.width, size.height) >= 700.0) ? 1.25 : 1.0;   // iPad
    CGFloat left = MAX(safe.left, 14.0), right = size.width - MAX(safe.right, 14.0);
    CGFloat top = MAX(safe.top, 8.0) + 22.0*k, bottom = size.height - MAX(safe.bottom, 14.0);

    _pad.frame = self.bounds;

    // Thumb cluster, laid out around the action button
    CGFloat x = right - 40.0*k, y = bottom - 44.0*k;
    [self place:_action  atX:x            y:y            scale:k];
    [self place:_run     atX:x -  74.0*k  y:y +  10.0*k  scale:k];
    [self place:_take    atX:x -  60.0*k  y:y -  54.0*k  scale:k];
    [self place:_drop    atX:x +   4.0*k  y:y -  74.0*k  scale:k];
    [self place:_item    atX:x +   0.0*k  y:y - 144.0*k  scale:k];
    [self place:_lookout atX:x -  66.0*k  y:y - 118.0*k  scale:k];
    [self place:_sleep   atX:x - 122.0*k  y:y -  38.0*k  scale:k];

    [self place:_menu    atX:left + 22.0*k   y:top scale:k];
    [self place:_split   atX:left + 74.0*k   y:top scale:k];
    for (int i = 0; i < CE_PRISONERS; i++)
        [self place:_prisoners[i] atX:size.width/2.0 + (i - 1.5)*52.0*k y:top scale:k];
}

- (void)safeAreaInsetsDidChange
{
    [super safeAreaInsetsDidChange];
    [self setNeedsLayout];
}

#pragma mark State

- (UIImage*)imageForSprite:(int)sprite
{
    uint32_t pixels[32*32];
    int w = 0, h = 0;
    UIImage* image = _sprites[@(sprite)];
    if (image != nil)
        return image;
    if (!ce_copy_sprite(sprite, pixels, 32*32, &w, &h))
        return nil;

    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CGContextRef context = CGBitmapContextCreate(pixels, (size_t)w, (size_t)h, 8, (size_t)w*4, space,
        (CGBitmapInfo)kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
    CGImageRef cg = CGBitmapContextCreateImage(context);
    image = [UIImage imageWithCGImage:cg];
    CGImageRelease(cg);
    CGContextRelease(context);
    CGColorSpaceRelease(space);
    _sprites[@(sprite)] = image;
    return image;
}

- (void)setControlsHidden:(BOOL)hidden
{
    _controlsHidden = hidden;
    _hasStatus = NO;            // refresh everything on the next update
}

- (void)updateWithStatus:(const ce_status*)s
{
    if (_hasStatus && memcmp(s, &_status, sizeof(_status)) == 0)
        return;
    BOOL first = !_hasStatus;
    ce_status old = _status;
    _status = *s;
    _hasStatus = YES;

    BOOL playing = (s->phase == CE_PHASE_PLAYING);
    _pad.hidden = !playing || self.controlsHidden;
    if (!playing)
    {
        if (first || old.phase == CE_PHASE_PLAYING)
            [self releaseAll];
        return;
    }

    BOOL gone = s->shot[s->prisoner] || s->escaped[s->prisoner];
    for (int i = 0; i < CE_PRISONERS; i++)
    {
        PadButton* b = _prisoners[(NSUInteger)i];
        [b setSprite:[self imageForSprite:s->face[i]] title:nil];
        b.lit = (i == s->prisoner);
        b.alarmed = s->pursued[i] && !s->shot[i];
        b.accessibilityValue = s->shot[i] ? @"Shot" : s->escaped[i] ? @"Escaped" : s->in_solitary[i] ? @"In solitary" :
            s->pursued[i] ? @"Being chased" : nil;
    }

    _action.enabled = !gone && !s->sleeping;
    _run.enabled = !gone && !s->crawling && !s->sleeping;
    [_run setTitle:(s->running ? @"Walk" : @"Run") symbol:(s->running ? @"tortoise.fill" : @"hare.fill")];
    _run.lit = s->running;
    _take.enabled = !gone && s->can_pick_up;
    _take.lit = _take.enabled;
    _drop.enabled = !gone && s->item != 0 && !s->crawling;
    _item.enabled = !gone;
    [_item setSprite:[self imageForSprite:s->item_sprite]
               title:(s->item_count > 1 ? [NSString stringWithFormat:@"×%d", s->item_count] : (s->item ? @"Next" : @"Empty"))];
    _item.accessibilityLabel = @"Next item";
    _lookout.enabled = !gone && !s->sleeping;
    _lookout.lit = s->stooging;
    _sleep.hidden = gone || !s->can_sleep;
    [_sleep setTitle:(s->sleeping ? @"Wake" : @"Sleep") symbol:(s->sleeping ? @"sun.max.fill" : @"bed.double.fill")];
}

- (void)releaseAll
{
    [self endStick];
    for (UIView* v in _pad.subviews)
        if ([v isKindOfClass:[PadButton class]])
        {
            [(PadButton*)v cancelTrackingWithEvent:nil];
            ((PadButton*)v).highlighted = NO;
        }
    ce_release_all();
}

#pragma mark Touches outside of the buttons: stick and taps

- (void)endStick
{
    _stickTouch = nil;
    _stickBase.hidden = YES;
    _stickKnob.hidden = YES;
    ce_set_stick(0.0f, 0.0f);
}

- (void)tapAt:(CGPoint)p
{
    CGRect r = self.pictureRect;
    if (r.size.width <= 0.0)
        return;
    ce_tap((float)((p.x - r.origin.x)*CE_WIDTH/r.size.width), (float)((p.y - r.origin.y)*CE_HEIGHT/r.size.height));
}

- (void)touchesBegan:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event
{
    if (self.onTouch)
        self.onTouch();
    for (UITouch* t in touches)
    {
        CGPoint p = [t locationInView:self];
        if (_stickTouch == nil && _status.phase == CE_PHASE_PLAYING && p.x < self.bounds.size.width*0.45)
        {
            _stickTouch = t;
            _stickOrigin = p;
            _stickStart = t.timestamp;
            _stickMoved = NO;
        }
        else
            [self tapAt:p];
    }
}

- (void)touchesMoved:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event
{
    if (_stickTouch == nil || ![touches containsObject:_stickTouch])
        return;
    CGPoint p = [_stickTouch locationInView:self];
    CGFloat dx = p.x - _stickOrigin.x, dy = p.y - _stickOrigin.y, length = hypot(dx, dy);
    if (!_stickMoved && length < kStickThreshold)
        return;
    _stickMoved = YES;
    if (length > kStickRadius)
    {   // Drag the base along, so that changing direction never takes a long way back
        _stickOrigin.x += dx*(1.0 - kStickRadius/length);
        _stickOrigin.y += dy*(1.0 - kStickRadius/length);
        dx = p.x - _stickOrigin.x;
        dy = p.y - _stickOrigin.y;
    }
    _stickBase.center = _stickOrigin;
    _stickKnob.center = CGPointMake(_stickOrigin.x + dx, _stickOrigin.y + dy);
    _stickBase.hidden = NO;
    _stickKnob.hidden = NO;
    ce_set_stick((float)(dx/kStickRadius), (float)(dy/kStickRadius));
}

- (void)touchesEnded:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event
{
    if (_stickTouch == nil || ![touches containsObject:_stickTouch])
        return;
    BOOL tap = !_stickMoved && (event.timestamp - _stickStart) < kTapDuration;
    CGPoint origin = _stickOrigin;
    [self endStick];
    if (tap)
        [self tapAt:origin];
}

- (void)touchesCancelled:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event
{
    if (_stickTouch != nil && [touches containsObject:_stickTouch])
        [self endStick];
}

@end
