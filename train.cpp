#define TRAIN
#include "vision.hpp"
using namespace fc;
int wmain(int argc,wchar_t** argv){
    if(argc!=2&&argc!=3)return 1;
    bool full=argc==3&&wstring(argv[2])==L"--fullscreen";
    if(argc==3&&!full)return 1;
    auto im=loadImage(argv[1]);Layout g=locate(im);
    cerr<<"Geometry "<<g.x[0]<<" "<<g.y<<" "<<g.scale<<"\n";
    ifstream input(full?"fullscreen.txt":"example.txt");Board b=readBoard(input);
    Glyph templates[56]{};
    for(int i=0;i<8;i++)for(int j=0;j<b.len[i];j++)
        templates[b.col[i][j]]=extract(im,g,g.x[i],g.row(j));
    ofstream file(full?"fullscreen_glyphs.hpp":"glyphs.hpp");
    file<<"// Quantized corner samples, ordered by rank and suit.\nconstexpr const char *"
        <<(full?"fullGlyphs":"glyphs")<<"[]={\n";
    for(int c=4;c<56;c++){
        file<<"\"";
        for(auto v:templates[c])file<<char('A'+v);
        file<<"\",\n";
    }
    file<<"};\n";return !file;
}
