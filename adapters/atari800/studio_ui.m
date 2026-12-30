#import <CoreText/CoreText.h>
#import <Foundation/Foundation.h>
#include "studio_ui.h"

/* Cache the small, rasterized panels. Nothing here is drawn into a game buffer. */
typedef struct {
    SDL_Texture *texture;
    SDL_Surface *image;
    int top,screenHeight,screenWidth;
    int width,height;
    char key[1024];
} Panel;
static Panel panels[UI_COUNT];
static SDL_Surface *canvas;

/* Composite only the cached panel onto a private movie buffer. No display
   readback, window borders or mutations of the emulator's raster. */
const uint32_t *Studio_Compose(int kind,const uint32_t *pixels,int w,int h)
{
    Panel *p=&panels[kind];
    if (!p->image || !p->screenHeight || !p->screenWidth) return pixels;
    if (canvas && (canvas->w!=w || canvas->h!=h)) { SDL_FreeSurface(canvas); canvas=NULL; }
    if (!canvas) canvas=SDL_CreateRGBSurfaceWithFormat(0,w,h,32,SDL_PIXELFORMAT_ARGB8888);
    if (!canvas || canvas->pitch!=4*w) return pixels;
    uint32_t *out=canvas->pixels;
    if (kind==UI_CARD) {
        for (int i=0;i<w*h;i++) {
            uint32_t c=pixels[i];
            unsigned rb=(((c&0xff00ff)*46+0x070024*209)>>8)&0xff00ff;
            unsigned g=(((c&0xff00)*46+0x0c00*209)>>8)&0xff00;
            out[i]=0xff000000|rb|g;
        }
    } else memcpy(out,pixels,4*w*h);
    double k=fmin((double)w/p->screenWidth,(double)h/p->screenHeight);
    if (kind==UI_CONSOLE) k=(double)w/p->screenWidth;
    SDL_Rect dst={0,0,ceil(p->width*k),ceil(p->height*k)};
    dst.x=kind==UI_WATCH ? 12 : (w-dst.w)/2;
    dst.y=kind==UI_CARD ? (h-dst.h)/2 : kind==UI_WATCH ? 12 : round(p->top*k);
    return SDL_BlitScaled(p->image,NULL,canvas,&dst)==0 ? out : pixels;
}

void Studio_ClearUI(void)
{
    SDL_FreeSurface(canvas);
    canvas=NULL;
    for (int i=0;i<UI_COUNT;i++) {
        SDL_FreeSurface(panels[i].image);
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
        if (kind==UI_CARD || kind==UI_CONSOLE || kind==UI_WATCH) {
            SDL_FreeSurface(p->image);
            p->image=SDL_CreateRGBSurfaceWithFormat(0,width,height,32,SDL_PIXELFORMAT_RGBA32);
            if (p->image) {
                memcpy(p->image->pixels,CGBitmapContextGetData(ctx),width*height*4);
                SDL_SetSurfaceBlendMode(p->image,SDL_BLENDMODE_BLEND);
            }
        }
        CGContextRelease(ctx);
        p->width=width;
        p->height=height;
        SDL_strlcpy(p->key,key,sizeof p->key);
    }
    p->top=top; p->screenWidth=rw; p->screenHeight=rh;
    int x=(rw-width)/2,y=top;
    if (kind==UI_CARD) y=(rh-height)/2;
    if (kind==UI_RECORDING) { x=rw-width-10*scale; y=10*scale; }
    if (kind==UI_WATCH) { x=10*scale; y=10*scale; }
    if (kind==UI_NOTICE) y=rh-height-10*scale;
    if (p->texture) SDL_RenderCopy(renderer,p->texture,NULL,&(SDL_Rect){x,y,width,height});
}

void Studio_Card(SDL_Renderer *r,int selected,const char *mode,int fullscreen,int recording,int page,int overlays)
{
    @autoreleasepool {
        int w,h;
        SDL_GetRendererOutputSize(r,&w,&h);
        double scale=fmin(fmin(w/510.,h/430.),fmax(1.,fmin(w/650.,h/530.)));
        char key[100];
        snprintf(key,sizeof key,"%d %s %d %d %d %d",selected,mode ?: "-",fullscreen,recording,page,overlays);
        double height=page ? 222 : 369;
        panel(r,UI_CARD,key,scale,444,height,0,^(CGContextRef ctx){
            box(ctx,CGRectMake(0,0,444,height),22,0x394263,1);
            box(ctx,CGRectMake(1,1,442,height-2),21,0x0d1430,1);
            box(ctx,CGRectMake(30,height-48,5,21),2.5,0xffca08,1);
            label(ctx,page==2 ? "Settings  /  Recording" : page ? "Settings" : "A800 Remake Studio",
                  48,height-46,23,1,-1,0xfff6e3);
            const char *names[]={"Display mode","Fullscreen",
                recording ? "Stop recording" : "Record video from gameplay","Settings","Quit"};
            const char *values[]={mode ?: "Unavailable",fullscreen ? "On" : "Off","Ctrl+R","›",""};
            if (page) {
                names[0]=page==1 ? "Recording" : "Record UI overlays";
                values[0]=page==1 ? "›" : overlays ? "On" : "Off";
                names[1]="Back"; values[1]="Esc";
            }
            for (int i=0;i<(page ? 2 : STUDIO_ROWS);i++) {
                double y=height-97-49*i;
                int focus=selected==i;
                if (focus) box(ctx,CGRectMake(16,y-15,412,45),11,0xffca08,1);
                unsigned text=focus ? 0x09112a : (!page && !i && !mode) ? 0x828da8 : 0xf3f5ff;
                label(ctx,names[i],31,y,17,focus,-1,text);
                label(ctx,values[i],413,y,15,0,1,focus ? text : 0xabb9db);
            }
            box(ctx,CGRectMake(30,53,384,1),0,0x303b5a,1);
            label(ctx,page ? "↑ ↓   Navigate       Enter   Select       Esc   Back" : "↑ ↓   Navigate       Enter   Select       Esc   Close",222,22,14,0,0,0xb4bed6);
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

void Studio_Console(SDL_Renderer *r,const char *lines,const char *input,int top)
{
    @autoreleasepool {
        char key[1024];
        snprintf(key,sizeof key,"%s>%s",lines,input);
        int w,h;
        SDL_GetRendererOutputSize(r,&w,&h);
        double scale=fmin(w/760.,h/480.);
        panel(r,UI_CONSOLE,key,scale,748,244,top,^(CGContextRef ctx){
            box(ctx,CGRectMake(0,0,748,244),12,0x070c24,.94);
            label(ctx,"A800   /   Developer Console",20,214,17,1,-1,0x68ebdb);
            label(ctx,"PAUSED     ·     ↑ ↓  History     ·     Esc  Resume",728,215,14,0,1,0xc3cade);
            box(ctx,CGRectMake(14,10,720,34),7,0x1e2b47,1);
            label(ctx,">",24,22,17,1,-1,0xffc362);
            NSString *prompt=[[NSString stringWithUTF8String:input] stringByAppendingString:@"_"];
            label(ctx,prompt.UTF8String,46,22,16,1,-1,0xffffff);
            int y=176;
            for (NSString *line in [[NSString stringWithUTF8String:lines] componentsSeparatedByString:@"\n"]) {
                const char *s=line.UTF8String;
                double width=label(NULL,s,0,0,16,0,0,0);
                label(ctx,s,21,y,width>704 ? 16*704/width : 16,0,-1,*s=='>' ? 0x92adcf : 0xe7efff);
                y-=23;
            }
        });
    }
}

/* Decode data only on explicit console requests. Recheck imported bundles. */
int Studio_Warp(const char *name,int pairs[16][2],char *names,size_t size)
{
    @autoreleasepool {
        const char *raw=getenv("ARS_WARPS");
        if (!raw || strlen(raw)>16384) return 0;
        NSData *data=[NSData dataWithBytes:raw length:strlen(raw)];
        NSDictionary *items=[NSJSONSerialization JSONObjectWithData:data options:0 error:nil];
        if (![items isKindOfClass:NSDictionary.class] || items.count>16) return 0;
        for (NSString *key in [items.allKeys sortedArrayUsingSelector:@selector(compare:)]) {
            if ([key rangeOfString:@"^[a-z][a-z0-9_-]{0,23}\\z" options:NSRegularExpressionSearch].location==NSNotFound)
                return 0;
            if (names) {
                SDL_strlcat(names," ",size);
                SDL_strlcat(names,key.UTF8String,size);
            }
        }
        if (!name) return 0;
        NSArray *rows=items[[NSString stringWithUTF8String:name]];
        if (![rows isKindOfClass:NSArray.class] || !rows.count || rows.count>16) return 0;
        int n=0;
        for (NSArray *row in rows) {
            if (![row isKindOfClass:NSArray.class] || row.count!=2) return 0;
            for (int j=0;j<2;j++) {
                NSNumber *v=row[j];
                if (![v isKindOfClass:NSNumber.class] || CFGetTypeID((__bridge CFTypeRef)v)==CFBooleanGetTypeID() ||
                    v.doubleValue!=v.intValue || v.intValue<0 || v.intValue>(j ? 255 : 32767)) return 0;
                pairs[n][j]=v.intValue;
            }
            for (int i=0;i<n;i++) if (pairs[i][0]==pairs[n][0]) return 0;
            n++;
        }
        return n;
    }
}
