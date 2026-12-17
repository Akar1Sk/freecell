#pragma once
#include "solver.hpp"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <cmath>
#ifndef TRAIN
#include "glyphs.hpp"
#include "fullscreen_glyphs.hpp"
#endif
namespace fc {
struct Image{
    int w,h;
    vector<uint32_t> pixels;
    Image(int w,int h):w(w),h(h),pixels(size_t(w)*h){}
    uint32_t get(int x,int y)const{
        return unsigned(x)<unsigned(w)&&unsigned(y)<unsigned(h)?pixels[y*w+x]:0;
    }
    bool white(int x,int y)const{
        auto p=get(x,y);
        return (p&255)>203&&((p>>8)&255)>203&&((p>>16)&255)>203;
    }
};
inline Image loadImage(const wchar_t *path){
    Gdiplus::GdiplusStartupInput si;
    ULONG_PTR token;
    if(Gdiplus::GdiplusStartup(&token,&si,nullptr))throw runtime_error("GDI+ startup failed");
    struct Done{ULONG_PTR t;~Done(){Gdiplus::GdiplusShutdown(t);}} done{token};
    Gdiplus::Bitmap bmp(path);
    int w=bmp.GetWidth(),h=bmp.GetHeight();
    if(w<200||h<200||w>16000||h>10000)throw runtime_error("Cannot open screenshot");
    Image img(w,h);
    Gdiplus::Rect rect(0,0,w,h);
    Gdiplus::BitmapData data;
    if(bmp.LockBits(&rect,Gdiplus::ImageLockModeRead,PixelFormat32bppARGB,&data))
        throw runtime_error("Cannot decode screenshot");
    for(int y=0;y<h;y++)memcpy(img.pixels.data()+y*w,(U*)data.Scan0+y*data.Stride,w*4);
    bmp.UnlockBits(&data);
    return img;
}
struct Layout{
    int x[8]{},y=0;
    double scale=1;
    int step(double v)const{return lround(v*scale);}
    int row(int j)const{return y+step(53.22*j);}
    int center(int i)const{
        if(i<8)return x[i];
        if(i<12)return x[i-8]-step(54.5);
        return x[i-8]+step(52);
    }
    int upper()const{return y-step(219.5);}
};
// Locate the white top edge of eight equally spaced cards. No game metadata.
inline Layout locate(const Image &im){
    for(int y=im.h/8;y<im.h/2;y++){
        int l[8],r[8],n=0;
        for(int x=0;x<im.w;){
            if(!im.white(x,y)){x++;continue;}
            int start=x;
            while(x<im.w&&im.white(x,y))x++;
            if(x-start<im.h*.075||x-start>im.h*.19)continue;
            if(n>=8){n++;break;}
            l[n]=start;r[n++]=x;
        }
        if(n!=8)continue;
        Layout g;
        for(int i=0;i<8;i++)g.x[i]=(l[i]+r[i])/2;
        g.scale=(g.x[7]-g.x[0])/(7*192.4);
        g.y=y;
        bool good=g.scale>=0.48&&g.scale<=4.5;
        for(int i=0;i<8;i++){
            if(i&&abs(g.x[i]-g.x[i-1]-g.step(192.4))>g.step(4))good=false;
            if(abs(r[i]-l[i]-g.step(128))>g.step(17))good=false;
            if(!im.white(g.x[i]-g.step(63),y+g.step(45)))good=false;
        }
        if(good)return g;
    }
    throw runtime_error("Cannot locate eight columns. Use a maximized initial deal with the calibrated theme.");
}
constexpr int W=20,H=40;
using Glyph=array<U,W*H>;
inline int ink(uint32_t p){
    int r=(p>>16)&255,g=(p>>8)&255,b=p&255;
    if(g>r+15||g>b+45)return 0;
    return clamp((240-g+7)/15,0,15);
}
inline Glyph extract(const Image &im,const Layout &g,int cx,int top){
    Glyph v{};
    for(int j=0;j<H;j++)for(int i=0;i<W;i++)
        v[j*W+i]=ink(im.get(cx+g.step(i-63),top+g.step(j+6)));
    return v;
}
#ifndef TRAIN
struct Recognition{ int card=0,error=0,margin=0; };
struct Reader{
    Glyph ref[56]{};
    explicit Reader(const Layout &g){
        auto samples=abs(g.scale-1.085)<.04?fullGlyphs:glyphs;
        for(int c=4;c<56;c++)for(int i=0;i<W*H;i++)ref[c][i]=samples[c-4][i]-'A';
    }
    Recognition read(const Image &im,const Layout &g,int x,int y)const{
        // Align each printed index by a few pixels. Rank and suit vote independently.
        constexpr int pad=3,P=W+pad*2;
        U p[P*(H+pad*2)];
        int red=0,total=0;
        for(int j=-pad;j<H+pad;j++)for(int i=-pad;i<W+pad;i++){
            auto rgb=im.get(x+g.step(i-63),y+g.step(j+6));
            int a=ink(rgb);p[(j+pad)*P+i+pad]=a;
            if(i>=2&&i<18&&j>=0&&j<H){
                total+=a;
                if(int(rgb>>16&255)>int(rgb>>8&255)+70)red+=a;
            }
        }
        if(total<1150)return {};
        int color=red>total/2;
        int rankCost[14],suitCost[4];
        fill_n(rankCost,14,INT_MAX);fill_n(suitCost,4,INT_MAX);
        for(int c=4+color;c<56;c+=2){
            int &rc=rankCost[rankOf(c)],&sc=suitCost[suit(c)];
            for(int dy=-2;dy<=2;dy++)for(int dx=-2;dx<=2;dx++){
                int a=0,b=0;
                const U *base=p+(pad+dy)*P+pad+dx;
                for(int j=0;j<22;j++)for(int i=0;i<W;i++)
                    a+=abs(base[j*P+i]-ref[c][j*W+i]);
                rc=min(rc,a);
                for(int j=23;j<40;j++)for(int i=2;i<18;i++)
                    b+=abs(base[j*P+i]-ref[c][j*W+i]);
                sc=min(sc,b);
            }
        }
        int r=min_element(rankCost+1,rankCost+14)-rankCost;
        int s=min_element(suitCost,suitCost+4)-suitCost;
        int sum=rankCost[r]+suitCost[s],m=suitCost[s^2]-suitCost[s];
        for(int i=1;i<=13;i++)if(i!=r)m=min(m,rankCost[i]-rankCost[r]);
        return {4*r+s,sum,m};
    }
    Board initial(const Image &im,const Layout &g,bool debug=false)const{
        Board b;bool seen[56]{};bool bad=false;
        for(int i=0;i<8;i++){
            for(int j=0;j<6+(i<4);j++){
                auto [c,e,m]=read(im,g,g.x[i],g.row(j));
                bool fail=!c||e>1450||m<40||seen[c];
                if(debug||fail)cerr<<i+1<<"/"<<j+1<<" "<<name(c)<<" cost "<<e<<" margin "<<m<<(fail?" FAIL":"")<<"\n";
                if(fail)bad=true;
                seen[c]=true;b.col[i][b.len[i]++]=c;
            }
        }
        if(bad)throw runtime_error("Uncertain or duplicate cards. No input sent.");
        return b;
    }
};
#endif
}
