// Standalone regression test: g++ -std=c++17 engine/linux/test-popup-text.cpp -o /tmp/test-popup && /tmp/test-popup
#include "../../NOLF/ClientShellDLL/PopupTextLayout.h"
#include <cassert>
#include <cstdio>

int main()
{
    using namespace LTPopupLayout;
    auto measure = [](const std::string& s) {
        int n = 0;
        for (char c : s) n += (c == 'W' ? 13 : c == 'i' ? 3 : c == ' ' ? 4 : 8);
        return n;
    };
    for (auto dim : std::vector<std::pair<int,int>>{{640,480},{1024,768},{1366,768},{1920,1080},{2560,1080},{320,240}})
    {
        const int w = dim.first, h = dim.second;
        const Rect r = ReadingRect(w,h,20,140,620);
        const int safe = std::min(w,h*4/3);
        assert(r.left >= (w-safe)/2 && r.right <= (w+safe)/2);
        assert(r.left == w-r.right || std::abs(r.left-(w-r.right)) <= 2);
        assert(r.top >= h*44/100 && r.bottom <= h*92/100);
        assert(r.left < r.right && r.top < r.bottom);
        int limit = r.right-r.left-1;
        std::string body = "Memo:\r\n\r\n";
        for (int i=0; i<100; ++i) body += "Wide words and tiny letters. ";
        body += "END";
        auto lines = Wrap(body,limit,measure);
        assert(lines.size()>3 && lines[0].text=="Memo:" && lines[1].text.empty());
        assert(lines.back().text.size()>=3 && lines.back().text.substr(lines.back().text.size()-3)=="END");
        for (auto line : lines) assert(line.width==measure(line.text) && line.width<=limit);
        int pitch=18, height=r.bottom-r.top-1;
        int n=LinesPerPage(height,pitch,(int)lines.size());
        assert(n>0 && (std::min(n,(int)lines.size()) + ((int)lines.size()>n ? 1 : 0))*pitch<=height);
        int seen=0;
        for (int first=0; first<(int)lines.size(); first+=n)
            seen+=std::min(n,(int)lines.size()-first);
        assert(seen==(int)lines.size());
        assert(LinesPerPage(height,pitch,1)==height/pitch);
    }
    auto lines=Wrap("WWWWiiii a b\rC\n\nD",26,measure);
    assert(lines.size()==7);
    assert(lines[0].text=="WW" && lines[1].text=="WW" && lines[2].text=="iiii a");
    assert(lines[3].text=="b" && lines[4].text=="C" && lines[5].text.empty() && lines[6].text=="D");
    auto longword=Wrap(std::string(2000,'W'),26,measure);
    assert(longword.size()==1000);
    for(auto line:longword) assert(line.text=="WW");
    std::puts("popup safe area, actual-width wrapping, CR/LF and paging: OK");
}
