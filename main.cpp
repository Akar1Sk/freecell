#include "player.hpp"
using namespace fc;
static void usage(){
    cout<<"FreeCell | Windows 11\n"
          "  freecell play       F8 scans + solves + clicks, ESC stops\n"
          "  freecell scan       F8 scans + solves only\n"
          "  freecell image FILE read a screenshot\n"
          "  freecell solve FILE read 8 columns of text (or - for stdin)\n"
          "  freecell bench N    solve N random deals with replay verification\n"
          "  freecell test FILE  test vision and execution against example screenshot\n"
          "  --threads 1..12  --opt MS  --limit MS  --delay 3..100  --interval MS  --settle MS\n"
          "  --auto 0|1|2   --click   --drag   --single   --verbose\n";
}
inline void require(bool x,const char* reason){if(!x)throw runtime_error(reason);}
inline void testCapacity(){
    // Test all 16 occupancy patterns, both occupied and empty targets,
    // with six more empty columns available. None may raise the limit.
    for(int mask=0;mask<16;mask++)for(int n=2;n<=6;n++){
        Board b;
        int free=4;
        for(int j=0;j<4;j++)if(mask&(1<<j)){b.cell[j]=4+j;--free;}
        for(auto s:{"8H","7S","6D","5C","4D","3C"})b.col[0][b.len[0]++]=parseCard(s);
        int leading=b.col[0][6-n];
        b.col[1][b.len[1]++]=U((leading+4)^1);
        for(U dest:{1,2}){
            Move m{0,dest,U(n)};
            require(b.legal(m)==(n<=free+1),"Wrong free cell limit");
            require(auditGroup(b,m)==(n<=free+1),"Single-card replay disagrees");
        }
    }
    cout<<"160 group capacity checks OK"<<endl;
}
inline void test(const Image &im,Options opts){
    testCapacity();
    Layout g=locate(im);Reader reader(g);
    bool fullscreen=abs(im.w-1920)<=1&&abs(im.h-1080)<=1&&g.y==319&&g.x[0]==229&&abs(g.scale-1.085)<.001;
    require(fullscreen||(im.w==1913&&im.h==1030&&g.y==331&&g.x[0]==286&&abs(g.scale-1)<.001),
            "Use the fullscreen or maximized example screenshot for test");
    ifstream f(fullscreen?"fullscreen.txt":"example.txt");Board expected=readBoard(f);
    auto b=scan(reader,im,g,false);
    if(fullscreen){
        for(int i=0;i<8;i++){
            int cx=array{229,438,646,855,1064,1273,1481,1690}[i];
            require(abs(g.center(i)-cx)<=1,"Fullscreen column offset");
        }
        for(int i=8;i<12;i++){
            int cx=array{170,379,588,796}[i-8];
            require(abs(g.center(i)-cx)<=2&&abs(g.upper()-81)<=2,"Cell offset");
        }
    }
    for(int i=0;i<8;i++)for(int j=0;j<b.len[i];j++){
        require(b.col[i][j]==expected.col[i][j],"Incorrect card");
        for(int dx=-2;dx<=2;dx++)for(int dy=-2;dy<=2;dy++){
            auto r=reader.read(im,g,g.x[i]+dx,g.row(j)+dy);
            require(r.card==b.col[i][j]&&r.margin>=40&&r.error<=1450,"Shift test failed");
        }
    }
    cout<<"52 cards x 25 offsets OK"<<endl;
    // Reassign corners independently of the original layout.
    Image shuffled=im;
    for(int i=0;i<52;i++){
        int k=(i*17+19)%52;
        int from=g.x[k%8],to=g.x[i%8],dx=i%3-1,dy=i%5-2;
        for(int y=g.step(4);y<=g.step(48);y++)for(int x=g.step(-65);x<=g.step(-42);x++)
            shuffled.pixels[(g.row(i/8)+y)*im.w+to+x]=im.get(from+x+dx,g.row(k/8)+y+dy);
    }
    Board permuted=reader.initial(shuffled,locate(shuffled));
    for(int i=0;i<52;i++){
        int k=(i*17+19)%52;
        require(permuted.col[i%8][i/8]==b.col[k%8][k/8],"Reordered deal mismatch");
    }
    cout<<"Reordered corners OK"<<endl;
    // Regression: a twelve-card pile with an eight-card run cannot be
    // targeted reliably without observing the compressed spacing.
    for(int n=9;n<=19;n++){
        Board tall{};tall.len[3]=n;
        require(!reachable(tall,{3,2,8},opts),"Unsafe group allowed on long pile");
        int y=exposedY(g,n);
        for(int extent:{350,380,400,420,440}){
            int top=g.y+g.step(extent);
            require(y>top&&y<top+g.step(180),"Bottom card miss");
        }
    }
    for(int mode=0;mode<=2;mode++){
        opts.mode=mode;
        auto plan=checkedSolve(b,opts).plan;
        auto actions=schedule(b,plan,g,opts,im.w,im.h);
        require(actions.size()==plan.size(),"Input count mismatch");
        Board current=b;
        for(const Action &a:actions){
            auto m=a.move;
            require(a.x==g.center(m.from),"Wrong source column");
            if(m.from>=8)require(abs(a.y-g.upper()-g.step(90))<=1,"Wrong cell");
            else{
                int n=current.len[m.from];
                if(n>8){
                    require(m.n==1&&a.y==exposedY(g,n),"Unsafe long column click");
                }else{
                    int top=g.row(n-m.n);
                    int bottom=m.n==1?top+g.step(181):g.row(n-m.n+1);
                    require(a.y>top&&a.y<bottom,"Wrong card in column");
                }
            }
            current.play(m);current.collect(mode);
            require(current.won()?a.wait==0:a.wait>0,"Bad timing");
        }
        require(current.won(),"Unfinished");
    }
    cout<<"Precomputed input sequence OK, all three autoplay policies"<<endl;
}
int wmain(int argc,wchar_t **argv){
    try{
        SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        if(argc<2){usage();return 0;}
        wstring cmd(argv[1]);
        bool live=cmd==L"play"||cmd==L"scan";
        if(!live&&argc<3){usage();return 1;}
        Options opts;opts.click=live;int delay=34;bool verbose=false;
        auto num=[](wstring s,int lo,int hi){
            size_t pos;int n=stoi(s,&pos);
            if(pos!=s.size()||n<lo||n>hi)throw runtime_error("Number outside valid range");
            return n;
        };
        for(int i=live?2:3;i<argc;i++){
            wstring opt(argv[i]);
            if(opt==L"--click"){opts.click=true;continue;}
            if(opt==L"--drag"){opts.click=false;continue;}
            if(opt==L"--single"){opts.single=true;continue;}
            if(opt==L"--verbose"){verbose=true;continue;}
            if(++i>=argc)throw runtime_error("Missing argument");
            if(opt==L"--threads")opts.threads=num(argv[i],1,12);
            else if(opt==L"--opt")opts.opt=num(argv[i],0,60000);
            else if(opt==L"--limit")opts.limit=num(argv[i],1,60000);
            else if(opt==L"--delay")delay=num(argv[i],3,100);
            else if(opt==L"--settle")opts.settle=num(argv[i],1,200);
            else if(opt==L"--interval")opts.interval=num(argv[i],20,2000);
            else if(opt==L"--auto")opts.mode=num(argv[i],0,2);
            else throw runtime_error("Unknown option");
        }
        if(live){playLive(cmd==L"play",opts,delay,verbose);return 0;}
        if(cmd==L"bench")return bench(num(argv[2],1,1000000),opts);
        if(cmd==L"test"){test(loadImage(argv[2]),opts);return 0;}
        Board b;
        if(cmd==L"solve"){
            if(wstring(argv[2])==L"-")b=readBoard(cin);
            else{ifstream input(argv[2]);b=readBoard(input);}
        }else if(cmd==L"image"){
            auto im=loadImage(argv[2]);Layout g=locate(im);Reader reader(g);
            b=scan(reader,im,g,verbose);
        }else{usage();return 1;}
        auto result=checkedSolve(b,opts);
        show(b,result.plan,opts.mode,cout);return 0;
    }catch(const exception &e){cerr<<"Error: "<<e.what()<<"\n";return 1;}
}
