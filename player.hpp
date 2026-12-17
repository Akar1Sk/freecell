#pragma once
#include "vision.hpp"
#include "bench.hpp"
#include <mmsystem.h>
namespace fc {
inline bool escape(){return GetAsyncKeyState(VK_ESCAPE)&0x8000;}
struct TimerResolution{
    TimerResolution(){timeBeginPeriod(1);}
    ~TimerResolution(){timeEndPeriod(1);}
};
struct Screen{
    HWND window=GetForegroundWindow();
    RECT box{};
    HDC desktop=nullptr,mem=nullptr;
    HBITMAP dib=nullptr;HGDIOBJ old=nullptr;void *bits=nullptr;
    int w=0,h=0;
    Screen(){
        wchar_t title[512]{};
        GetWindowTextW(window,title,512);
        wstring s(title);transform(s.begin(),s.end(),s.begin(),::towlower);
        if(s.find(L"solitaire")==wstring::npos&&s.find(L"\u7eb8\u724c")==wstring::npos)
            throw runtime_error("Focus Solitaire before pressing F8.");
        if(!GetWindowRect(window,&box))throw runtime_error("No window");
        MONITORINFO mon{};mon.cbSize=sizeof(mon);
        GetMonitorInfoW(MonitorFromWindow(window,MONITOR_DEFAULTTONEAREST),&mon);
        IntersectRect(&box,&box,&mon.rcMonitor);
        w=box.right-box.left;h=box.bottom-box.top;
        if(w<800||h<500)throw runtime_error("Maximize the game.");
        
        desktop=GetDC(nullptr);mem=CreateCompatibleDC(desktop);
        BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
        bi.bmiHeader.biWidth=w;bi.bmiHeader.biHeight=-h;bi.bmiHeader.biPlanes=1;
        bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
        dib=CreateDIBSection(desktop,&bi,DIB_RGB_COLORS,&bits,nullptr,0);
        if(!dib||!mem)throw runtime_error("Screen initialization failed");
        old=SelectObject(mem,dib);
    }
    ~Screen(){
        if(!dib)return;
        SelectObject(mem,old);DeleteObject(dib);DeleteDC(mem);ReleaseDC(nullptr,desktop);
    }
    void stopKeys(){
        if(escape())throw runtime_error("Stopped: ESC pressed.");
        if(GetAsyncKeyState(VK_RBUTTON)&0x8000)throw runtime_error("Stopped: right button.");
    }
    void check(bool wait=false){
        auto t=Clock::now();
        for(;;){
            stopKeys();
            HWND active=GetForegroundWindow();
            if(active==window&&IsWindow(window))return;
            if(!wait||ms(t)>=550)throw runtime_error("Stopped: Solitaire lost foreground focus.");
            Sleep(8);
        }
    }
    Image captureInitial(){
        if(!dib)throw runtime_error("Initial snapshot already taken");
        Image im(w,h);
        check(true);
        if(!BitBlt(mem,0,0,im.w,im.h,desktop,box.left,box.top,SRCCOPY|CAPTUREBLT))
            throw runtime_error("Screen capture failed");
        GdiFlush();
        memcpy(im.pixels.data(),bits,im.pixels.size()*4);
        SelectObject(mem,old);DeleteObject(dib);DeleteDC(mem);ReleaseDC(nullptr,desktop);
        mem=nullptr;desktop=nullptr;dib=nullptr;bits=nullptr;
        return im;
    }
    void click(int x,int y,int delay,int settle){
        if(GetAsyncKeyState(VK_LBUTTON)&0x8000)throw runtime_error("Release left button");
        mouse(x,y,0,true);Sleep(settle);
        mouse(x,y,MOUSEEVENTF_LEFTDOWN,true);
        Sleep(delay);
        // Always release, even when focus changes during the click.
        INPUT up{};up.type=INPUT_MOUSE;up.mi.dwFlags=MOUSEEVENTF_LEFTUP;
        if(SendInput(1,&up,sizeof(up))!=1)throw runtime_error("Mouse release failed");
    }
    void mouse(int x,int y,DWORD action=0,bool wait=false){
        check(wait);
        if(x<0||y<0||x>=w||y>=h)throw runtime_error("Outside window");
        POINT pt{box.left+x,box.top+y};
        if(GetAncestor(WindowFromPoint(pt),GA_ROOT)!=window)throw runtime_error("Obstruction over game");
        INPUT in{};in.type=INPUT_MOUSE;
        in.mi.dwFlags=MOUSEEVENTF_ABSOLUTE|MOUSEEVENTF_VIRTUALDESK|MOUSEEVENTF_MOVE|action;
        in.mi.dx=LONG((pt.x-GetSystemMetrics(SM_XVIRTUALSCREEN)+0.5)*65536/GetSystemMetrics(SM_CXVIRTUALSCREEN));
        in.mi.dy=LONG((pt.y-GetSystemMetrics(SM_YVIRTUALSCREEN)+0.5)*65536/GetSystemMetrics(SM_CYVIRTUALSCREEN));
        if(SendInput(1,&in,sizeof(in))!=1)throw runtime_error("Mouse input failed");
    }
    void drag(int x,int y,int tx,int ty,int delay){
        if(GetAsyncKeyState(VK_LBUTTON)&0x8000)throw runtime_error("Release left button");
        mouse(x,y,0,true);Sleep(2);
        mouse(x,y,MOUSEEVENTF_LEFTDOWN,true);
        try{
            Sleep(delay);
            mouse(x+(tx-x)/5,y+(ty-y)/5);Sleep(delay);
            mouse(tx,ty);Sleep(delay);
            mouse(tx,ty,MOUSEEVENTF_LEFTUP);
        }catch(...){
            INPUT up{};up.type=INPUT_MOUSE;up.mi.dwFlags=MOUSEEVENTF_LEFTUP;
            SendInput(1,&up,sizeof(up));throw;
        }
    }
};
struct Action{
    Move move;
    int x,y,tx,ty,wait;
};
// Up to eight rows, use the original pitch. For a longer pile only target
// the broad overlap of plausible exposed bottom cards, never a narrow strip.
inline int exposedY(const Layout &g,int n){
    if(n>8)return g.y+g.step(495);
    return n?g.row(n-1)+g.step(70):g.y+g.step(80);
}
inline vector<Action> schedule(Board b,const Plan &p,const Layout &g,const Options &opt,int width,int height){
    vector<Action> actions;
    auto exposed=[&](int pile){
        if(pile>=8)return g.upper()+g.step(90);
        return exposedY(g,b.len[pile]);
    };
    for(size_t i=0;i<p.size();i++){
        Move m=p[i];
        if(!auditGroup(b,m)||!b.legal(m)||!allowed(b,m,opt))throw runtime_error("Invalid planned input at step "+to_string(i+1));
        int a=m.from,d=m.to,y=exposed(a);
        if(m.n>1){
            int j=b.len[a]-m.n;
            y=(g.row(j)+g.row(j+1))/2;
        }
        if(d==12)d=12+array{1,2,3,0}[suit(b.top(a))];
        Action act{m,g.center(a),y,g.center(d),exposed(d),0};
        auto inside=[&](int x,int y){return x>=0&&x<width&&y>0&&y<height-g.step(70);};
        if(!inside(act.x,act.y)||!inside(act.tx,act.ty))throw runtime_error("Plan outside play area");
        b.play(m);
        Plan autos;b.collect(opt.mode,&autos);
        if(i+1<p.size()){
            int next=p[i+1].from;
            bool same=next==a||next==m.to;
            // Precompute delays for input lockout and automatic foundation animations.
            act.wait=(opt.interval*(100+26*same+65*int(autos.size()))+50)/100;
        }
        actions.push_back(act);
    }
    if(!b.won())throw runtime_error("Incomplete plan");
    return actions;
}
inline Result checkedSolve(Board b,Options opt){
    Result r=solve(b,opt);
    cerr<<fixed<<setprecision(2)<<"Search "<<r.elapsed<<" ms, "<<r.expanded<<" states, "<<r.plan.size()<<" inputs\n";
    if(r.plan.empty())throw runtime_error("No solution found within search budget.");
    return r;
}
inline Board scan(const Reader &reader,const Image &im,const Layout &g,bool verbose){
    auto t=Clock::now();
    Board b=reader.initial(im,g,verbose);
    // Validate blank free cells and the initial column heights on this same frame.
    for(int i=0;i<4;i++){
        if(im.white(g.center(i+8)-g.step(60),g.upper()+g.step(92)))
            throw runtime_error("Expected four empty free cells");
    }
    for(int i=0;i<8;i++){
        int x=g.center(i)-g.step(60),y=g.row(b.len[i]-1);
        if(!im.white(x,y+g.step(165))||im.white(x,y+g.step(196)))
            throw runtime_error("Unexpected column height");
    }
    cerr<<fixed<<setprecision(2)<<"Read and checked 52 cards in "<<ms(t)<<" ms\n";
    b.print(cout);cout.flush();
    return b;
}
inline void playLive(bool play,Options opts,int delay,bool verbose){
    TimerResolution timer;
    cout<<(play?(opts.click?"PLAY / ONE CLICK":"PLAY / DRAG"):"SCAN ONLY")<<" | Focus fullscreen or maximized Solitaire. F8 starts. ESC stops.\n"<<flush;
    while(!(GetAsyncKeyState(VK_F8)&0x8000)){
        if(escape())return;
        Sleep(6);
    }
    auto started=Clock::now();
    Screen screen;
    Board b;Layout g;
    {
        Image im=screen.captureInitial();
        g=locate(im);
        b=scan(Reader(g),im,g,verbose);
    } // No image, template reader or capture resources remain during playback.
    auto plan=checkedSolve(b,opts).plan;
    auto actions=schedule(b,plan,g,opts,screen.w,screen.h);
    if(!play){show(b,plan,opts.mode,cout);return;}
    ofstream log("last-run.txt");b.print(log);show(b,plan,opts.mode,log);
    log<<(opts.click?"One click":"Drag")<<" | Initial capture only\n"
       <<"Frame "<<screen.w<<"x"<<screen.h<<" origin "<<screen.box.left<<","<<screen.box.top
       <<" scale="<<g.scale<<" delay="<<delay<<" interval="<<opts.interval<<" settle="<<opts.settle<<endl;
    try{
        size_t i=0;
        for(const Action &a:actions){
            auto m=a.move;
            log<<++i<<" "<<places[m.from]<<" -> "<<places[m.to]<<" x"<<int(m.n)
               <<" "<<a.x<<","<<a.y<<" wait="<<a.wait
               <<" sourceRows="<<(m.from<8?int(b.len[m.from]):1)
               <<" free="<<b.capacity()-1<<" max="<<b.capacity()<<" elapsedMs="<<int(ms(started))<<endl;
            b.play(m);b.collect(opts.mode);
            if(verbose)cerr<<"Input "<<i<<"/"<<actions.size()<<" at "<<a.x<<","<<a.y<<"\n";
            if(opts.click)screen.click(a.x,a.y,delay,opts.settle);
            else screen.drag(a.x,a.y,a.tx,a.ty,delay);
            auto until=Clock::now()+chrono::milliseconds(a.wait);
            while(Clock::now()<until){
                screen.check(true);
                auto left=chrono::duration_cast<chrono::milliseconds>(until-Clock::now()).count();
                Sleep(clamp<int>(int(left),1,8));
            }
        }
        log<<"Inputs sent. No screen verification."<<endl;
        cout<<actions.size()<<" inputs sent in "<<ms(started)<<" ms. Game result not checked.\n";
    }catch(const exception &e){log<<"Error: "<<e.what()<<endl;throw;}
}
}
