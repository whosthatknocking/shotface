#pragma once
// Shared with the desktop proof renderer. Coordinates are physical display pixels.
#include <stdint.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

namespace dial {
constexpr int size = 466, mid = size/2;
enum Font { Small, Label, Reading, Compact, Clock, Large };
constexpr uint16_t rgb(unsigned c) {
    return ((c>>8)&0xf800) | ((c>>5)&0x7e0) | ((c>>3)&31);
}
constexpr uint16_t ink=rgb(0x212529), red=rgb(0xd0223c), gray=rgb(0x575f64),
                   steel=rgb(0xc1c5c7), white=0xffff;
constexpr uint16_t faces[] = {white,rgb(0xbad8e4),red,rgb(0xf9de58),steel,ink};

struct View {
    const char *time, *status;
    bool clock, fahrenheit;
    unsigned finish, minute;
    float coffee, steam;
    uint32_t ms;
    bool cleaning, automatic, manual, manualResult, lastShot;
    const char *date="";
};

enum Action { None, Inspect, ChangeFinish, ShowClock, ToggleUnits, TapTimer };
inline Action hit(int x,int y,bool clock) {
    int dx=x-mid, dy=y-mid;
    if (dx*dx+dy*dy >= mid*mid) return None;
    if (clock) return Inspect;
    if (y<135) return x<mid ? ChangeFinish : ShowClock;
    return y>=331 ? ToggleUnits : TapTimer;
}

struct Canvas {
    uint16_t *pixels;
    const uint8_t *atlas;

    void plot(int x,int y,uint16_t color,unsigned alpha) {
        if (unsigned(x)>=size || unsigned(y)>=size || !alpha) return;
        auto &p=pixels[y*size+x];
        if (alpha>=255) { p=color; return; }
        unsigned a=(alpha+4)>>3;
        unsigned bg=(p|(unsigned(p)<<16))&0x07e0f81f;
        unsigned fg=(color|(unsigned(color)<<16))&0x07e0f81f;
        unsigned v=(bg+(((fg-bg)*a)>>5))&0x07e0f81f;
        p=uint16_t(v|(v>>16));
    }
    // A round-ended stroke with a one-pixel antialiased edge.
    void stroke(float x,float y,float u,float v,float width,uint16_t color) {
        float r=width*0.5f+0.5f, dx=u-x, dy=v-y;
        float inv=1.f/(dx*dx+dy*dy+0.00001f);
        int right=int(fmaxf(x,u)+r), bottom=int(fmaxf(y,v)+r);
        for (int j=int(fminf(y,v)-r);j<=bottom;++j)
            for (int i=int(fminf(x,u)-r);i<=right;++i) {
                float t=((i-x)*dx+(j-y)*dy)*inv;
                t=t<0 ? 0 : t>1 ? 1 : t;
                float a=i-x-t*dx, b=j-y-t*dy;
                float coverage=r-sqrtf(a*a+b*b);
                if (coverage>0) plot(i,j,color,unsigned(coverage*255));
            }
    }
    const uint8_t *glyph(Font font,char ch) const {
        uint32_t offset;
        memcpy(&offset,atlas+4*(128*font+(ch&127)),4);
        return atlas+offset;
    }
    int width(const char *s,Font font,int spacing=0) const {
        int w=0;
        for (;*s;++s) w+=glyph(font,*s)[4]+spacing;
        return w-spacing;
    }
    void text(const char *s,int x,int baseline,Font font,uint16_t color,int spacing=0) {
        x-=width(s,font,spacing)/2;
        for (;*s;++s) {
            const uint8_t *g=glyph(font,*s);
            for (int j=0;j<g[1];++j)
                for (int i=0;i<g[0];++i)
                    plot(x+int8_t(g[2])+i,baseline-int8_t(g[3])+j,color,g[5+j*g[0]+i]);
            x+=g[4]+spacing;
        }
    }
    void sweep(float seconds,uint16_t fg,uint16_t accent) {
        constexpr float unit=0.07853981634f; // 4.5 degrees per second
        for (int i=0;i<=60;++i) {
            float a=(i-30)*unit, x=sinf(a), y=-cosf(a);
            int r=i%10==0 ? 187 : i%5==0 ? 193 : 199;
            stroke(mid+r*x,mid+r*y,mid+209*x,mid+209*y,i%5 ? 2 : 4,fg);
            if (i%10==0 && i>0 && i<60) {
                char n[4];
                snprintf(n,sizeof(n),"%d",i);
                text(n,mid+166*x,mid+166*y+7,Small,fg);
            }
        }
        // Join sub-second samples, then finish exactly at the indicated time.
        float px=0,py=0;
        for (int i=0;;++i) {
            float t=fminf(seconds,i*0.25f), a=(t-30)*unit;
            float x=sinf(a), y=-cosf(a), u=mid+219*x, v=mid+219*y;
            if (i) stroke(px,py,u,v,6,accent);
            if (t>=seconds) {
                stroke(mid+182*x,mid+182*y,u,v,7,accent);
                stroke(u,v,u,v,12,accent);
                break;
            }
            px=u; py=v;
        }
    }
    // The atlas maps ASCII @ to the degree sign.
    void temperature(const char *label,int x,float c,bool fahrenheit,uint16_t fg,uint16_t muted) {
        text(label,x,365,Small,muted,2);
        char s[20]="--";
        if (isfinite(c) && c>=-50 && c<=250)
            snprintf(s,sizeof(s),"%.1f@%c",fahrenheit ? c*1.8f+32 : c,fahrenheit?'F':'C');
        text(s,x,401,Reading,fg);
    }
    void render(const View &v) {
        const unsigned f=v.finish%6;
        const uint16_t bg=v.clock ? 0 : faces[f];
        const uint16_t fg=f==2 || f==5 ? white : ink;
        const uint16_t muted=fg==white ? white : f==0 ? gray : ink;
        const uint16_t accent=f==2 ? white : red;
        for (int i=0;i<size*size;i++) pixels[i]=bg;
        if (v.clock) {
            int x=mid+int(v.minute%5)*3-6, y=int((v.minute/5)%5)*3-6;
            bool dated=v.date[0]!=0;
            text("SHOTFACE",x,(dated?116:135)+y,Small,steel,5);
            text(v.time,x,(dated?238:265)+y,Clock,white);
            if (dated) text(v.date,x,296+y,Reading,steel);
            int divider=(dated?331:303)+y;
            stroke(x-16,divider,x+16,divider,5,red);
            text(v.status,x,divider+49,Label,steel,1);
            return;
        }
        uint32_t tenths=v.ms/100;
        sweep(v.cleaning ? 0 : fminf(60,tenths*0.1f),fg,accent);
        text("SHOTFACE",192,112,Small,fg,2);
        stroke(254,105,254,105,7,accent);
        text(v.time,297,112,Small,fg,1);
        const char *mode=v.cleaning?"BACKFLUSH":v.automatic?"BREWING":v.manual?"MANUAL":
            v.manualResult?"MANUAL RESULT":v.lastShot?"LAST SHOT":"SHOT TIMER";
        text(mode,mid,159,Label,v.automatic || v.manual ? accent : fg,3);
        char number[20]="--";
        if (!v.cleaning) snprintf(number,sizeof(number),"%u.%u",unsigned(tenths/10),unsigned(tenths%10));
        Font font=Large;
        if (width(number,font)>290) font=Clock;
        if (width(number,font)>290) font=Compact;
        if (width(number,font)>290) font=Reading;
        text(number,mid,font==Large?282:font==Clock?265:font==Compact?255:239,font,fg);
        text("SECONDS",mid,318,Small,muted,3);
        stroke(123,335,343,335,1,muted);
        stroke(mid,354,mid,398,1,muted);
        temperature("COFFEE",161,v.coffee,v.fahrenheit,fg,muted);
        temperature("STEAM",305,v.steam,v.fahrenheit,fg,muted);
        stroke(213,430,253,430,5,accent);
    }
};
} // namespace dial
