//
//  AudioOutput.m
//  Colditz Escape for iOS
//
//  Part of Colditz Escape, copyright (C) 2008-2025 Aperture Software and contributors.
//  Free software under the GNU General Public License, version 3 or later.
//

#import "AudioOutput.h"
#import <AVFoundation/AVFoundation.h>
#import "colditz_embed.h"

enum { kChunk = 512 };

@implementation AudioOutput
{
    AVAudioEngine* _engine;
    BOOL _wanted;
}

- (instancetype)init
{
    if ((self = [super init]))
    {
        NSNotificationCenter* center = NSNotificationCenter.defaultCenter;
        [center addObserver:self selector:@selector(interrupted:)
                       name:AVAudioSessionInterruptionNotification object:nil];
        [center addObserver:self selector:@selector(rebuild)
                       name:AVAudioSessionMediaServicesWereResetNotification object:nil];
        [center addObserver:self selector:@selector(configurationChanged:)
                       name:AVAudioEngineConfigurationChangeNotification object:nil];
    }
    return self;
}

- (void)dealloc
{
    [NSNotificationCenter.defaultCenter removeObserver:self];
    [_engine stop];
}

- (void)build
{
    AVAudioFormat* format = [[AVAudioFormat alloc] initStandardFormatWithSampleRate:CE_SAMPLE_RATE channels:2];
    // This runs on the audio thread, so it sticks to plain C
    AVAudioSourceNode* source = [[AVAudioSourceNode alloc] initWithFormat:format renderBlock:
        ^OSStatus(BOOL* silence, const AudioTimeStamp* time, AVAudioFrameCount frames, AudioBufferList* list)
    {
        int16_t mixed[2*kChunk];
        AVAudioFrameCount done = 0;
        while (done < frames)
        {
            AVAudioFrameCount n = MIN(frames - done, (AVAudioFrameCount)kChunk);
            ce_audio_render(mixed, n);
            for (UInt32 b = 0; b < list->mNumberBuffers; b++)
            {
                float* out = (float*)list->mBuffers[b].mData + done;
                for (AVAudioFrameCount i = 0; i < n; i++)
                    out[i] = mixed[2*i + (b & 1)] / 32768.0f;
            }
            done += n;
        }
        return noErr;
    }];

    _engine = [[AVAudioEngine alloc] init];
    [_engine attachNode:source];
    [_engine connect:source to:_engine.mainMixerNode format:format];
    [_engine prepare];
}

- (void)start
{
    NSError* error = nil;
    AVAudioSession* session = AVAudioSession.sharedInstance;

    _wanted = YES;
    [session setCategory:AVAudioSessionCategoryAmbient error:&error];
    [session setActive:YES error:&error];
    if (_engine == nil)
        [self build];
    if (!_engine.isRunning && ![_engine startAndReturnError:&error])
        NSLog(@"Could not start audio: %@", error);
}

- (void)stop
{
    _wanted = NO;
    [_engine pause];
}

- (void)rebuild
{
    dispatch_async(dispatch_get_main_queue(), ^{
        self->_engine = nil;
        if (self->_wanted)
            [self start];
    });
}

- (void)configurationChanged:(NSNotification*)note
{
    // For example when headphones get plugged in
    dispatch_async(dispatch_get_main_queue(), ^{
        if (self->_wanted && note.object == self->_engine)
            [self start];
    });
}

- (void)interrupted:(NSNotification*)note
{
    NSUInteger type = [note.userInfo[AVAudioSessionInterruptionTypeKey] unsignedIntegerValue];
    dispatch_async(dispatch_get_main_queue(), ^{
        if (type == AVAudioSessionInterruptionTypeEnded && self->_wanted)
            [self start];
    });
}

@end
