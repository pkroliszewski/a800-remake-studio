/* Optional macOS integration test. No game cartridge, display or microphone. */
#import <AVFoundation/AVFoundation.h>
#include "movie.h"
#include <assert.h>
#include <unistd.h>

static void record(unsigned bytes,unsigned channels,unsigned rate)
{
    static uint32_t pixels[336*240];
    int16_t pcm[2*960];
    uint8_t u8[2*960];
    Movie_Start("test/room.1.rom",336,240,50);
    assert(Movie_Active());
    for (unsigned i=0;i<30;i++) {
        unsigned samples=channels*rate/50;
        for (unsigned j=0;j<samples;j++) {
            pcm[j]=(j%32-16)*300;
            u8[j]=128+pcm[j]/256;
        }
        Movie_Audio(bytes==1 ? (void *)u8 : (void *)pcm,samples,rate,channels,bytes);
        for (unsigned j=0;j<336*240;j++) pixels[j]=0xff001122|(i<<18);
        Movie_Frame(pixels,336,240);
        assert(Movie_Active());
        usleep(20000);
    }
    Movie_Stop();
    assert(!Movie_Active());
}

int main(void)
{
    @autoreleasepool {
        record(1,1,44100);
        record(2,2,48000);
        NSFileManager *fm=NSFileManager.defaultManager;
        NSArray *files=[fm contentsOfDirectoryAtPath:@"recordings" error:nil];
        assert(files.count==2);
        for (NSString *name in files) {
            assert([name rangeOfString:@"^room\\.1_[0-9]{12}(_2)?\\.mp4$"
                    options:NSRegularExpressionSearch].location==0);
            NSURL *url=[NSURL fileURLWithPath:[@"recordings" stringByAppendingPathComponent:name]];
            AVURLAsset *asset=[AVURLAsset URLAssetWithURL:url options:nil];
            for (NSString *type in @[AVMediaTypeVideo,AVMediaTypeAudio]) {
                AVAssetTrack *track=[asset tracksWithMediaType:type].firstObject;
                assert(track && fabs(CMTimeGetSeconds(track.timeRange.duration)-.6)<.002);
                CMFormatDescriptionRef desc=(__bridge CMFormatDescriptionRef)track.formatDescriptions.firstObject;
                FourCharCode code=CMFormatDescriptionGetMediaSubType(desc);
                if ([type isEqual:AVMediaTypeVideo]) {
                    assert(code==kCMVideoCodecType_H264);
                    assert(track.naturalSize.width==336 && track.naturalSize.height==240);
                } else assert(code==kAudioFormatMPEG4AAC);
            }
        }
        puts("PASS MP4 recording, 8/16-bit PCM, H.264, AAC, duration and unique filenames");
    }
}
