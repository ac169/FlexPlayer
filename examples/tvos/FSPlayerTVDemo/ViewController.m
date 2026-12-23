//
//  ViewController.m
//  FlexPlayerTVDemo
//
//  Created by debugly on 2024/5/23.
//

#import "ViewController.h"
#import <FlexPlayer/FlexPlayerKit.h>

#define kURL @"http://devimages.apple.com.edgekey.net/streaming/examples/bipbop_16x9/gear5/prog_index.m3u8"

@interface ViewController ()

@property(atomic, retain) id<FLMediaPlayback> player;

@end

@implementation ViewController

- (void)viewDidLoad {
    [super viewDidLoad];
    // Do any additional setup after loading the view.
    
#ifdef DEBUG
    [FlexPlayer setLogLevel:FL_LOG_DEBUG];
#else
    [FlexPlayer setLogLevel:FL_LOG_WARN];
#endif
    
    NSLog(@"ffmpegVersion:%@", [FlexPlayer ffmpegVersion]);
    NSLog(@"playerVersion:%@", [FlexPlayer playerVersion]);
    
    FLOptions *options = [FLOptions optionsByDefault];
    
    BOOL isVideoToolBox = YES;
    if (isVideoToolBox) {
        [options setPlayerOptionIntValue:3840    forKey:@"videotoolbox-max-frame-width"];
    } else {
        [options setPlayerOptionValue:@"fcc-i420" forKey:@"overlay-format"];
        [options setPlayerOptionValue:@"fcc-j420" forKey:@"overlay-format"];
        [options setPlayerOptionValue:@"fcc-yv12" forKey:@"overlay-format"];
        [options setPlayerOptionValue:@"fcc-nv12" forKey:@"overlay-format"];
        [options setPlayerOptionValue:@"fcc-bgra" forKey:@"overlay-format"];
        [options setPlayerOptionValue:@"fcc-bgr0" forKey:@"overlay-format"];
        [options setPlayerOptionValue:@"fcc-_es2" forKey:@"overlay-format"];
    }
    //开启硬解
    [options setPlayerOptionIntValue:isVideoToolBox forKey:@"videotoolbox_hwaccel"];

    self.player = [[FlexPlayer alloc] initWithContent:kURL options:options];
    self.player.view.autoresizingMask = UIViewAutoresizingFlexibleWidth|UIViewAutoresizingFlexibleHeight;
    self.player.view.frame = self.view.bounds;
//    self.player.view.frame = CGRectMake(0, 0, 414, 232);
    self.player.scalingMode = FLScalingModeAspectFit;
    self.player.shouldAutoplay = YES;
    
    FLSubtitlePreference p = self.player.subtitlePreference;
    p.PrimaryColour = 16776960;
    self.player.subtitlePreference = p;
    self.view.autoresizesSubviews = YES;
    [self.view addSubview:self.player.view];
}

- (void)viewWillAppear:(BOOL)animated
{
    [super viewWillAppear:animated];
    [self.player prepareToPlay];
}

- (void)viewDidDisappear:(BOOL)animated 
{
    [super viewDidDisappear:animated];
    [self.player shutdown];
}

@end
