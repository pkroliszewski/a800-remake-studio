#import <AVFoundation/AVFoundation.h>
#import <AudioToolbox/AudioToolbox.h>
#include "movie.h"
#include <time.h>

/* The emulated sample count is the timeline, independent of display refresh,
   hardware buffering and display size. Recorded UI pauses add silence. */
static AVAssetWriter *writer;
static AVAssetWriterInput *video, *audio;
static AVAssetWriterInputPixelBufferAdaptor *adaptor;
static CMAudioFormatDescriptionRef format;
static NSString *stem;
static unsigned width, height, rate, channels;
static int64_t cursor, frameStart, lastVideo;
static char message[512];
static CFAbsoluteTime expires;

int Movie_Active(void) { return writer != nil; }
const char *Movie_Message(void) { return CFAbsoluteTimeGetCurrent()<expires ? message : NULL; }

static void notify(NSString *text)
{
    fprintf(stderr,"Studio: %s\n",text.UTF8String);
    snprintf(message,sizeof message,"%s",text.UTF8String);
    expires=CFAbsoluteTimeGetCurrent()+4;
}

static void releaseMovie(void)
{
    if (format) CFRelease(format);
    format=NULL;
    writer=nil;
    video=nil;
    audio=nil;
    adaptor=nil;
    stem=nil;
}

static void fail(NSString *why)
{
    NSError *error=writer.error;
    if (error) fprintf(stderr,"Studio: %s\n",error.description.UTF8String);
    if (writer.status==AVAssetWriterStatusWriting) [writer cancelWriting];
    if (writer) [NSFileManager.defaultManager removeItemAtURL:writer.outputURL error:nil];
    releaseMovie();
    notify(why);
}

void Movie_Start(const char *rom,unsigned w,unsigned h,double fps)
{
    @autoreleasepool {
        if (writer) return;
        NSString *dir=[NSString stringWithUTF8String:getenv("ARS_RECORDINGS") ?: "recordings"];
        NSError *error=nil;
        if (![NSFileManager.defaultManager createDirectoryAtPath:dir withIntermediateDirectories:YES
                attributes:nil error:&error]) {
            notify(@"Cannot create recordings folder");
            return;
        }
        NSString *name=[NSString stringWithUTF8String:rom ?: ""].lastPathComponent.stringByDeletingPathExtension;
        stem=name.length ? name : @"game";
        NSString *tmp=[NSString stringWithFormat:@".%@.mp4",NSUUID.UUID.UUIDString];
        NSURL *url=[NSURL fileURLWithPath:[dir stringByAppendingPathComponent:tmp]];
        writer=[[AVAssetWriter alloc] initWithURL:url fileType:AVFileTypeMPEG4 error:&error];
        if (!writer) { fail(@"Cannot open recording"); return; }
        width=w; height=h; rate=channels=0;
        cursor=frameStart=0; lastVideo=-1;
        video=[AVAssetWriterInput assetWriterInputWithMediaType:AVMediaTypeVideo outputSettings:@{
            AVVideoCodecKey:AVVideoCodecTypeH264, AVVideoWidthKey:@(w), AVVideoHeightKey:@(h),
            AVVideoCompressionPropertiesKey:@{AVVideoAverageBitRateKey:@14000000,
                AVVideoExpectedSourceFrameRateKey:@(fps), AVVideoMaxKeyFrameIntervalKey:@60,
                AVVideoAllowFrameReorderingKey:@NO}}];
        video.mediaTimeScale=60000;
        adaptor=[AVAssetWriterInputPixelBufferAdaptor assetWriterInputPixelBufferAdaptorWithAssetWriterInput:video
            sourcePixelBufferAttributes:@{(id)kCVPixelBufferPixelFormatTypeKey:@(kCVPixelFormatType_32BGRA),
                (id)kCVPixelBufferWidthKey:@(w), (id)kCVPixelBufferHeightKey:@(h)}];
        audio=[AVAssetWriterInput assetWriterInputWithMediaType:AVMediaTypeAudio outputSettings:@{
            AVFormatIDKey:@(kAudioFormatMPEG4AAC), AVSampleRateKey:@48000,
            AVNumberOfChannelsKey:@2, AVEncoderBitRateKey:@192000}];
        video.expectsMediaDataInRealTime=audio.expectsMediaDataInRealTime=YES;
        if (![writer canAddInput:video]) { fail(@"Video encoder unavailable"); return; }
        [writer addInput:video];
        if (![writer canAddInput:audio]) { fail(@"Audio encoder unavailable"); return; }
        [writer addInput:audio];
        if (![writer startWriting]) { fail(@"Cannot start recording"); return; }
        [writer startSessionAtSourceTime:kCMTimeZero];
    }
}

void Movie_Stop(void)
{
    @autoreleasepool {
        if (!writer) return;
        time_t now=time(NULL);
        struct tm local;
        char stamp[32];
        localtime_r(&now,&local);
        strftime(stamp,sizeof stamp,"%Y%m%d%H%M",&local);
        if (lastVideo<0 || !cursor) { fail(@"Recording too short"); return; }
        if (writer.status!=AVAssetWriterStatusWriting) { fail(@"Recording failed"); return; }
        [writer endSessionAtSourceTime:CMTimeMake(cursor,rate)];
        [video markAsFinished];
        [audio markAsFinished];
        dispatch_semaphore_t done=dispatch_semaphore_create(0);
        [writer finishWritingWithCompletionHandler:^{ dispatch_semaphore_signal(done); }];
        dispatch_semaphore_wait(done,DISPATCH_TIME_FOREVER);
        if (writer.status!=AVAssetWriterStatusCompleted) { fail(@"Could not finalize recording"); return; }
        NSURL *src=writer.outputURL;
        for (unsigned i=1;;i++) {
            NSString *suffix=i==1 ? @"" : [NSString stringWithFormat:@"_%u",i];
            NSString *name=[NSString stringWithFormat:@"%@_%s%@.mp4",stem,stamp,suffix];
            NSURL *dest=[src.URLByDeletingLastPathComponent URLByAppendingPathComponent:name];
            NSError *err=nil;
            if ([NSFileManager.defaultManager moveItemAtURL:src toURL:dest error:&err]) {
                notify([@"Saved " stringByAppendingString:name]);
                break;
            }
            if (err.code!=NSFileWriteFileExistsError) {
                fprintf(stderr,"Studio: recording retained at %s\n",src.path.UTF8String);
                notify(@"Could not rename recording");
                break;
            }
        }
        releaseMovie();
    }
}

void Movie_Audio(const void *pcm,unsigned samples,unsigned hz,unsigned count,unsigned bytes)
{
    if (!writer || !samples) return;
    @autoreleasepool {
        if (rate && (hz!=rate || channels!=count)) {
            Movie_Stop();
            return;
        }
        if (!format) {
            rate=hz; channels=count;
            AudioStreamBasicDescription desc={.mSampleRate=hz,.mFormatID=kAudioFormatLinearPCM,
                .mFormatFlags=kAudioFormatFlagIsSignedInteger|kAudioFormatFlagIsPacked,
                .mBytesPerPacket=2*count,.mFramesPerPacket=1,.mBytesPerFrame=2*count,
                .mChannelsPerFrame=count,.mBitsPerChannel=16};
            if (CMAudioFormatDescriptionCreate(NULL,&desc,0,NULL,0,NULL,NULL,&format)) {
                fail(@"Audio format unavailable"); return;
            }
        }
        CMBlockBufferRef block=NULL;
        CMSampleBufferRef sample=NULL;
        size_t length=samples*2;
        OSStatus status=CMBlockBufferCreateWithMemoryBlock(NULL,NULL,length,NULL,NULL,0,length,kCMBlockBufferAssureMemoryNowFlag,&block);
        if (!status) {
            if (bytes==2) status=CMBlockBufferReplaceDataBytes(pcm,block,0,length);
            else {
                char *data=NULL;
                status=CMBlockBufferGetDataPointer(block,0,NULL,NULL,&data);
                if (!status) for (unsigned i=0;i<samples;i++)
                    ((int16_t *)data)[i]=(((const uint8_t *)pcm)[i]-128)*256;
            }
        }
        frameStart=cursor;
        CMSampleTimingInfo timing={CMTimeMake(1,rate),CMTimeMake(cursor,rate),kCMTimeInvalid};
        size_t stride=2*count;
        if (!status) status=CMSampleBufferCreateReady(NULL,block,format,samples/count,1,&timing,1,&stride,&sample);
        /* Unlike a video frame, a missing audio buffer would shorten the timeline. */
        for (int i=0;i<100 && !audio.readyForMoreMediaData &&
             writer.status==AVAssetWriterStatusWriting;i++)
            [NSThread sleepForTimeInterval:.001];
        BOOL ok=!status && audio.readyForMoreMediaData && [audio appendSampleBuffer:sample];
        if (sample) CFRelease(sample);
        if (block) CFRelease(block);
        if (!ok) {
            fprintf(stderr,"Studio: audio buffer status %d\n",(int)status);
            if (lastVideo>=0 && writer.status==AVAssetWriterStatusWriting) Movie_Stop();
            else fail(@"Recording stopped: audio write failed");
            return;
        }
        cursor+=samples/count;
    }
}

void Movie_PauseAudio(unsigned ms)
{
    static int16_t silence[4096];
    static unsigned remainder;
    if (!ms) { remainder=0; return; }
    if (!writer || !rate || !channels || channels>2) return;
    unsigned samples=(rate*ms+remainder)/1000;
    remainder=(rate*ms+remainder)%1000;
    while (samples && writer) {
        unsigned n=MIN(samples,4096/channels);
        Movie_Audio(silence,n*channels,rate,channels,2);
        samples-=n;
    }
}

void Movie_Frame(const uint32_t *pixels,unsigned w,unsigned h)
{
    if (!writer || !rate || frameStart==lastVideo) return;
    @autoreleasepool {
        if (width!=w || height!=h) { Movie_Stop(); return; }
        if (writer.status!=AVAssetWriterStatusWriting) { fail(@"Recording failed"); return; }
        if (!video.readyForMoreMediaData) return; /* Keep audio time when the encoder is busy. */
        CVPixelBufferRef buffer=NULL;
        if (!adaptor.pixelBufferPool || CVPixelBufferPoolCreatePixelBuffer(NULL,adaptor.pixelBufferPool,&buffer)) {
            fail(@"Video buffer unavailable"); return;
        }
        BOOL ok=CVPixelBufferLockBaseAddress(buffer,0)==kCVReturnSuccess;
        if (ok) {
            uint8_t *base=CVPixelBufferGetBaseAddress(buffer);
            size_t stride=CVPixelBufferGetBytesPerRow(buffer);
            for (unsigned y=0;y<h;y++) memcpy(base+y*stride,pixels+y*w,w*4);
            CVPixelBufferUnlockBaseAddress(buffer,0);
            ok=[adaptor appendPixelBuffer:buffer withPresentationTime:CMTimeMake(frameStart,rate)];
        }
        CVPixelBufferRelease(buffer);
        if (!ok) { fail(@"Recording stopped: video write failed"); return; }
        lastVideo=frameStart;
    }
}
