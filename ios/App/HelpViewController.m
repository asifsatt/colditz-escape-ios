//
//  HelpViewController.m
//  Colditz Escape for iOS
//
//  Part of Colditz Escape, copyright (C) 2008-2025 Aperture Software and contributors.
//  Free software under the GNU General Public License, version 3 or later.
//

#import "HelpViewController.h"

@implementation HelpViewController

+ (UITextView*)textView
{
    UITextView* view = [[UITextView alloc] init];
    view.editable = NO;
    view.backgroundColor = UIColor.systemBackgroundColor;
    view.textContainerInset = UIEdgeInsetsMake(16.0, 20.0, 24.0, 20.0);
    view.adjustsFontForContentSizeCategory = YES;
    return view;
}

- (void)loadView
{
    // Titles and paragraphs
    static NSString* const text[][2] = {
        { @"Your goal", @"Get your four prisoners out of the castle. Whoever leaves the grounds needs German papers, or he is taken "
            @"back to solitary. It is over once nobody is left who can still escape." },
        { @"Moving", @"Drag anywhere on the left side of the screen. The castle's walls run along the diagonals. Tap Run to go faster, "
            @"but guards will notice, and running is tiring. Sleep in your own quarters to recover." },
        { @"Switching prisoners", @"Tap a face at the top. The four-way button pauses the game and shows everybody: tap a view to take "
            @"over from there. A red ring means that a guard is after that prisoner." },
        { @"Items", @"Stand on an item and tap Take. Tap the item button to go through what you carry, and Use to use it." },
        { @"Doors", @"Walk into a locked door with the right item selected, and tap Use. Low security doors take a lock-pick, grade one "
            @"doors key one, and grade two doors key two. Each is used up." },
        { @"Tunnels", @"Open an entrance with a saw on wooden floors, a pick-axe on pavement, or a shovel on grass. You need a "
            @"candle to go in, and the shovel to open an exit from the inside." },
        { @"Guards", @"Stay where prisoners are allowed at that time of the day, and turn up for roll call. If a guard aims at you, "
            @"stop moving, or he will shoot. A stone slows down guards who run after you." },
        { @"Disguise", @"Select a guard's uniform and tap Use to put it on. Guards may still ask for a pass." },
        { @"Lookout", @"Leave a prisoner on Lookout, and you are switched to him if a guard comes close." },
        { @"Saving", @"The game is kept when you leave the app: tap Continue to carry on. You can also save up to six games from "
            @"the menu." },
        { @"Game controller", @"Left stick: move. A: use. X: sleep. Right trigger: run. Left trigger: lookout. D-pad: take, drop and "
            @"choose items. Shoulder buttons: switch prisoners. Menu and Options: menu and pause." },
        { @"Keyboard", @"Arrows: move. Space: use. R: run. T: take. D: drop. Q and E: choose items. 1 to 4: prisoners. "
            @"L: lookout. S: sleep. P: pause. Esc: menu." },
        { @"Credits", @"Escape From Colditz was created by Mike Halsall and John Law, with intro music by Bjørn Lynne, and published by "
            @"Digital Magic Software in 1991. The Colditz Escape engine is by Aperture Software. This is a modified version for iOS.\n\n"
            @"This program comes with absolutely no warranty. It is free software, and you are welcome to redistribute it under the "
            @"terms of the GNU General Public License, version 3 or later. Original source code: "
            @"https://github.com/aperture-software/colditz-escape" },
    };
    UITextView* view = [HelpViewController textView];
    view.dataDetectorTypes = UIDataDetectorTypeLink;

    NSMutableAttributedString* all = [[NSMutableAttributedString alloc] init];
    NSMutableParagraphStyle* titleStyle = [[NSMutableParagraphStyle alloc] init];
    titleStyle.paragraphSpacingBefore = 14.0;
    titleStyle.paragraphSpacing = 2.0;
    for (size_t i = 0; i < sizeof(text)/sizeof(text[0]); i++)
    {
        [all appendAttributedString:[[NSAttributedString alloc]
            initWithString:[text[i][0] stringByAppendingString:@"\n"]
            attributes:@{ NSFontAttributeName: [UIFont preferredFontForTextStyle:UIFontTextStyleHeadline],
                          NSForegroundColorAttributeName: UIColor.labelColor,
                          NSParagraphStyleAttributeName: titleStyle }]];
        [all appendAttributedString:[[NSAttributedString alloc]
            initWithString:[text[i][1] stringByAppendingString:@"\n"]
            attributes:@{ NSFontAttributeName: [UIFont preferredFontForTextStyle:UIFontTextStyleBody],
                          NSForegroundColorAttributeName: UIColor.secondaryLabelColor }]];
    }
    view.attributedText = all;
    self.view = view;
}

- (void)viewDidLoad
{
    [super viewDidLoad];
    self.title = @"How to play";
    self.navigationItem.rightBarButtonItem = [[UIBarButtonItem alloc]
        initWithBarButtonSystemItem:UIBarButtonSystemItemDone target:self action:@selector(done)];
    self.navigationItem.leftBarButtonItem = [[UIBarButtonItem alloc]
        initWithTitle:@"Licence" style:UIBarButtonItemStylePlain target:self action:@selector(showLicence)];
}

- (void)done
{
    [self dismissViewControllerAnimated:YES completion:nil];
}

- (void)showLicence
{
    UIViewController* page = [[UIViewController alloc] init];
    UITextView* view = [HelpViewController textView];
    NSMutableString* text = [NSMutableString string];
    for (NSString* name in @[ @"LICENSING", @"LICENSE" ])
    {
        NSURL* url = [NSBundle.mainBundle URLForResource:name withExtension:@"txt"];
        NSString* part = url ? [NSString stringWithContentsOfURL:url encoding:NSUTF8StringEncoding error:nil] : nil;
        if (part != nil)
            [text appendFormat:@"%@\n\n", part];
    }
    view.text = text;
    view.font = [UIFont preferredFontForTextStyle:UIFontTextStyleFootnote];
    page.title = @"Licence";
    page.view = view;
    [self.navigationController pushViewController:page animated:YES];
}

@end
