// Synthetic PE32 fixture: tests installed-game resource lookup without game data.
#include "ltperes.h"
#include <cassert>
#include <cstring>
#include <vector>
#include <cstdio>
static void w16(std::vector<unsigned char>& b,size_t p,unsigned x)
{ b[p]=x&255; b[p+1]=(x>>8)&255; }
static void w32(std::vector<unsigned char>& b,size_t p,unsigned x)
{ w16(b,p,x); w16(b,p+2,x>>16); }
int main()
{
    std::vector<unsigned char> b(2048,0);
    b[0]='M'; b[1]='Z'; w32(b,0x3c,0x80);
    memcpy(&b[0x80],"PE\0\0",4); w16(b,0x86,1); w16(b,0x94,224);
    const size_t opt=0x98,sec=opt+224,R=0x200;
    w16(b,opt,0x10b); w32(b,opt+96+16,0x1000); w32(b,opt+96+20,0x600);
    w32(b,sec+8,0x600); w32(b,sec+12,0x1000);w32(b,sec+16,0x600);w32(b,sec+20,R);
    auto dir=[&](size_t o,unsigned names,unsigned ids){w16(b,R+o+12,names);w16(b,R+o+14,ids);};
    auto entry=[&](size_t o,unsigned name,unsigned target){w32(b,R+o,name);w32(b,R+o+4,target);};
    auto name=[&](size_t p,const char* s){w16(b,R+p,strlen(s));for(size_t i=0;s[i];i++)w16(b,R+p+2+i*2,s[i]);};
    const unsigned sub=0x80000000u;
    dir(0,1,1); entry(16,sub|0x100,sub|0x30);entry(24,6,sub|0x60);
    dir(0x30,1,0);entry(0x40,sub|0x110,sub|0x90);
    dir(0x60,0,1);entry(0x70,1,sub|0xb0);
    dir(0x90,0,1);entry(0xa0,1033,0xd0);
    dir(0xb0,0,1);entry(0xc0,1033,0xe0);
    name(0x100,"TEXT");name(0x110,"INTRO");
    const char message[]="Synthetic resource##";
    w32(b,R+0xd0,0x1200);w32(b,R+0xd4,sizeof(message)-1);
    memcpy(&b[R+0x200],message,sizeof(message)-1);b[R+0x200+sizeof(message)-1]=0x7f;
    // String table block 1, entry 0 has "OK", remaining 15 are empty.
    w32(b,R+0xe0,0x1300);w32(b,R+0xe4,36);
    w16(b,R+0x300,2); w16(b,R+0x302,'O');w16(b,R+0x304,'K');
    CLTPEStringTable t;assert(t.Load(b.data(),b.size()));
    assert(t.GetTextCount()==1 && t.GetCount()==1);
    assert(!strcmp(t.FindText("INTRO"),message)); assert(!strcmp(t.Find(0),"OK"));
    assert(t.FindText("MISSING")==nullptr);
    t.Clear();assert(!t.FindText("INTRO"));
    // Truncated custom-name pointer must not read beyond the image.
    entry(16,sub|0x7ffffff0u,sub|0x30);
    assert(t.Load(b.data(),b.size()));assert(t.GetTextCount()==0);
    puts("PASS: named PE TEXT lookup, NUL termination, ordinary string table, malformed name");
}
