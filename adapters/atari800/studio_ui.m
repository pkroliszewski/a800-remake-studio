#import <CoreText/CoreText.h>
#import <Foundation/Foundation.h>
#include "studio_ui.h"

/* Cache the small, rasterized panels. Nothing here is drawn into a game buffer. */
typedef struct {
    SDL_Texture *texture;
    int width,height;
    char key[640];
} Panel;
static Panel panels[UI_COUNT];

void Studio_ClearUI(void)
{
    for (int i=0;i<UI_COUNT;i++) {
        if (panels[i].texture) SDL_DestroyTexture(panels[i].texture);
        panels[i]=(Panel){0};
    }
}

static void fill(CGContextRef ctx,unsigned rgb,double alpha)
{
    CGContextSetRGBFillColor(ctx,(rgb>>16)/255.,((rgb>>8)&255)/255.,(rgb&255)/255.,alpha);
}

static void box(CGContextRef ctx,CGRect rect,double radius,unsigned rgb,double alpha)
{
    CGPathRef path=CGPathCreateWithRoundedRect(rect,radius,radius,NULL);
    fill(ctx,rgb,alpha);
    CGContextAddPath(ctx,path);
    CGContextFillPath(ctx);
    CGPathRelease(path);
}

/* Alignment is -1 left, 0 centered, 1 right. Coordinates start at bottom left. */
static double label(CGContextRef ctx,const char *s,double x,double y,double size,int bold,int align,unsigned rgb)
{
    CTFontRef font=CTFontCreateUIFontForLanguage(bold?kCTFontUIFontEmphasizedSystem:kCTFontUIFontSystem,size,NULL);
    NSDictionary *attrs=@{(__bridge id)kCTFontAttributeName:(__bridge id)font,
                          (__bridge id)kCTForegroundColorFromContextAttributeName:@YES};
    NSString *str=[NSString stringWithUTF8String:s] ?: @"";
    NSAttributedString *value=[[NSAttributedString alloc] initWithString:str attributes:attrs];
    CTLineRef line=CTLineCreateWithAttributedString((__bridge CFAttributedStringRef)value);
    double width=CTLineGetTypographicBounds(line,NULL,NULL,NULL);
    if (ctx) {
        fill(ctx,rgb,1);
        CGContextSetTextPosition(ctx,x-width*(align+1)/2,y);
        CTLineDraw(line,ctx);
    }
    CFRelease(line);
    CFRelease(font);
    return width;
}

static void panel(SDL_Renderer *renderer,int kind,const char *key,double scale,
                  double w,double h,int top,void (^draw)(CGContextRef))
{
    Panel *p=&panels[kind];
    int rw,rh;
    SDL_GetRendererOutputSize(renderer,&rw,&rh);
    scale=fmin(scale,(rw-8)/w);
    if (scale<=0) return;
    int width=ceil(w*scale),height=ceil(h*scale);
    if (!p->texture || p->width!=width || p->height!=height || strcmp(p->key,key)) {
        CGColorSpaceRef space=CGColorSpaceCreateDeviceRGB();
        CGContextRef ctx=CGBitmapContextCreate(NULL,width,height,8,width*4,space,
                            kCGImageAlphaPremultipliedLast|kCGBitmapByteOrder32Big);
        CGColorSpaceRelease(space);
        if (!ctx) return;
        CGContextScaleCTM(ctx,scale,scale);
        draw(ctx);
        unsigned char *data=CGBitmapContextGetData(ctx);
        /* SDL's software and GPU renderers both accept straight alpha. */
        for (int i=0;i<width*height;i++,data+=4)
            if (data[3] && data[3]!=255)
                for (int j=0;j<3;j++) data[j]=(data[j]*255+data[3]/2)/data[3];
        if (p->texture) SDL_DestroyTexture(p->texture);
        p->texture=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,width,height);
        if (p->texture) {
            SDL_SetTextureBlendMode(p->texture,SDL_BLENDMODE_BLEND);
            SDL_UpdateTexture(p->texture,NULL,CGBitmapContextGetData(ctx),width*4);
        }
        CGContextRelease(ctx);
        p->width=width;
        p->height=height;
        SDL_strlcpy(p->key,key,sizeof p->key);
    }
    int x=(rw-width)/2,y=top;
    if (kind==UI_CARD) y=(rh-height)/2;
    if (kind==UI_RECORDING) { x=rw-width-10*scale; y=10*scale; }
    if (kind==UI_NOTICE) y=rh-height-10*scale;
    if (p->texture) SDL_RenderCopy(renderer,p->texture,NULL,&(SDL_Rect){x,y,width,height});
}

void Studio_Card(SDL_Renderer *r,int selected,const char *mode,int fullscreen,int recording)
{
    @autoreleasepool {
        int w,h;
        SDL_GetRendererOutputSize(r,&w,&h);
        double scale=fmin(fmin(w/510.,h/430.),fmax(1.,fmin(w/650.,h/530.)));
        char key[100];
        snprintf(key,sizeof key,"%d %s %d %d",selected,mode ?: "-",fullscreen,recording);
        panel(r,UI_CARD,key,scale,444,320,0,^(CGContextRef ctx){
            box(ctx,CGRectMake(0,0,444,320),22,0x394263,1);
            box(ctx,CGRectMake(1,1,442,318),21,0x0d1430,1);
            box(ctx,CGRectMake(30,272,5,21),2.5,0xffca08,1);
            label(ctx,"A800 Remake Studio",48,274,23,1,-1,0xfff6e3);
            const char *names[]={"Display mode","Fullscreen",
                recording ? "Stop recording" : "Record video from gameplay","Quit"};
            const char *values[]={mode ?: "Unavailable",fullscreen ? "On" : "Off","Ctrl+R",""};
            for (int i=0;i<STUDIO_ROWS;i++) {
                double y=223-49*i;
                int focus=selected==i;
                if (focus) box(ctx,CGRectMake(16,y-15,412,45),11,0xffca08,1);
                unsigned text=focus ? 0x09112a : (!i && !mode) ? 0x828da8 : 0xf3f5ff;
                label(ctx,names[i],31,y,17,focus,-1,text);
                label(ctx,values[i],413,y,15,0,1,focus ? text : 0xabb9db);
            }
            box(ctx,CGRectMake(30,53,384,1),0,0x303b5a,1);
            label(ctx,"↑ ↓   Navigate       Enter   Select       Esc   Close",222,22,14,0,0,0xb4bed6);
        });
    }
}

void Studio_Label(SDL_Renderer *r,int kind,const char *text,int top)
{
    @autoreleasepool {
        int w,h;
        SDL_GetRendererOutputSize(r,&w,&h);
        double scale=fmax(.72,fmin(w/1060.,h/670.));
        int rec=kind==UI_RECORDING,hint=kind==UI_HINT;
        double size=hint ? 16 : 14;
        double width=ceil(label(NULL,text,0,0,size,1,0,0))+26+rec*16;
        panel(r,kind,text,scale,width,34,top,^(CGContextRef ctx){
            if (!hint) box(ctx,CGRectMake(0,0,width,34),12,0x070c24,.89);
            if (rec) box(ctx,CGRectMake(12,12,10,10),5,0xff4a50,1);
            label(ctx,text,13+rec*16,12,size,1,-1,0xfff6e3);
        });
    }
}
