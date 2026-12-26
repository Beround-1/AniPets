#pragma once
#include <windowsx.h>
#include <iterator>

constexpr int builtins = int(std::size(petKeys));
constexpr UINT choosePet = WM_APP+2;
constexpr const wchar_t* names[] = {
    L"Уголёк",L"Персик",L"Снежок",L"Дымка",L"Мокко",L"Сирень",L"Мика",L"Сора",L"Рин",
    L"Рэо",L"Кай",L"Аки"
};
static_assert(std::size(names)==builtins && std::size(variants)==builtins);
inline const wchar_t* petName(int index){
    return index<builtins?names[index]:extras[index-builtins].name.c_str();
}

inline Clip variant(int index, Clip action){
    for(size_t i=0;i<std::size(variants[0]);++i)
        if(variants[0][i].first==action.first)return index<builtins?variants[index][i]:extras[index-builtins].actions[i];
    return black_idle;
}

struct Gallery {
    HWND window=nullptr,owner=nullptr;
    Atlas atlas;
    int selected=0,focus=0,tick=0;
    double scale=1;
    bool initialized=false;
    std::wstring query;
    bool found=true;
    void search(){
        found=query.empty();
        for(int i=0;!found && i<petCount;++i){
            if(FindNLSStringEx(LOCALE_NAME_USER_DEFAULT,FIND_FROMSTART|NORM_IGNORECASE,
                               petName(i),-1,query.c_str(),-1,nullptr,nullptr,nullptr,0)>=0){
                found=true;focus=i;tick=0;
            }
        }
        InvalidateRect(window,nullptr,FALSE);
    }
    void clearSearch(){query.clear();found=true;}
    int px(int n)const{return int(std::round(n*scale));}
    ~Gallery(){if(window)DestroyWindow(window);}
    void open(HWND control,int current){
        if(window){SetForegroundWindow(window);return;}
        if(!initialized){atlas.init();initialized=true;}
        owner=control;selected=focus=current;tick=0;clearSearch();
        WNDCLASS wc{};
        wc.hInstance=GetModuleHandle(nullptr);
        wc.lpfnWndProc=proc;wc.lpszClassName=L"AniPets.Gallery";
        wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
        wc.hIcon=LoadIcon(wc.hInstance,MAKEINTRESOURCE(101));
        RegisterClass(&wc);
        POINT p{};GetCursorPos(&p);
        auto mon=MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST);
        MONITORINFO mi{};mi.cbSize=sizeof(mi);GetMonitorInfo(mon,&mi);
        RECT r=mi.rcWork;
        UINT dpi=96,b=96;GetDpiForMonitor(mon,MDT_EFFECTIVE_DPI,&dpi,&b);
        scale=std::min({dpi/96.,(r.bottom-r.top-64.)/590,(r.right-r.left-30.)/801});
        DWORD style=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU;
        RECT box{0,0,px(801),px(590)};
        AdjustWindowRectExForDpi(&box,style,FALSE,0,dpi);
        int w=box.right-box.left,h=box.bottom-box.top;
        window=CreateWindowEx(0,wc.lpszClassName,L"AniPets  •  Галерея",style,
            (r.left+r.right-w)/2,(r.top+r.bottom-h)/2,w,h,nullptr,nullptr,wc.hInstance,this);
        if(window){
            SetTimer(window,2,75,nullptr);
            ShowWindow(window,SW_SHOW);SetForegroundWindow(window);
        }
    }

    static int slot(int i){return i<12?(i%6)/2*4+i%2+(i/6)*2:i%12;}
    int petAt(int n)const{return focus<12?n/4*2+n%2+(n%4)/2*6:focus/12*12+n;}
    int first()const{return focus/12*12;}
    int end()const{return std::min(first()+12,petCount);}
    int pages()const{return (petCount+11)/12;}
    void page(int n){
        clearSearch();
        n=(n+pages())%pages();
        focus=selected/12==n?selected:n*12;tick=0;InvalidateRect(window,nullptr,FALSE);
    }
    int hit(int x,int y)const{
        for(int i=first();i<end();++i){
            int l=24+191*(slot(i)%4),t=86+153*(slot(i)/4);
            if(x>=px(l)&&x<px(l+179)&&y>=px(t)&&y<px(t+141))return i;
        }
        return -1;
    }
    void paint(HWND w,HDC target){
        RECT r;GetClientRect(w,&r);
        auto dc=CreateCompatibleDC(target);
        auto buffer=CreateCompatibleBitmap(target,r.right,r.bottom);
        auto prev=SelectObject(dc,buffer);
        auto box=[&](int x,int y,int width,int height,COLORREF color,int radius){
            auto brush=CreateSolidBrush(color);
            auto old=SelectObject(dc,brush);
            auto pen=SelectObject(dc,GetStockObject(NULL_PEN));
            RoundRect(dc,px(x),px(y),px(x+width),px(y+height),px(radius),px(radius));
            SelectObject(dc,pen);SelectObject(dc,old);DeleteObject(brush);
        };
        auto text=[&](const wchar_t* str,int x,int y,int width,int size,COLORREF color,int weight,bool center=false){
            auto font=CreateFont(-px(size),0,0,0,weight,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
            auto old=SelectObject(dc,font);
            SetTextColor(dc,color);SetBkMode(dc,TRANSPARENT);
            RECT a{px(x),px(y),px(x+width),px(y+size+9)};
            DrawText(dc,str,-1,&a,DT_SINGLELINE|DT_VCENTER|(center?DT_CENTER:DT_LEFT));
            SelectObject(dc,old);DeleteObject(font);
        };
        constexpr COLORREF ink=RGB(38,32,60),purple=RGB(100,66,216),muted=RGB(103,98,125);
        constexpr COLORREF colors[]={RGB(227,224,255),RGB(255,231,203),RGB(215,238,255),
            RGB(212,242,234),RGB(246,224,215),RGB(241,223,255),
            RGB(255,222,235),RGB(203,244,244),RGB(229,222,255),
            RGB(255,226,212),RGB(216,232,255),RGB(227,241,208)};
        static_assert(std::size(colors)==12);
        box(0,0,803,592,RGB(250,249,254),0);
        text(L"AniPets",25,12,180,30,ink,800);
        auto caption=std::to_wstring(petCount)+L" в коллекции";
        text(caption.c_str(),26,50,200,15,muted,400);
        box(211,22,290,38,RGB(237,234,247),18);
        auto hint=query.empty()?std::wstring(L"Начните вводить имя"):query;
        if(!found)hint=L"Не найдено · "+query;
        text(hint.c_str(),226,29,253,15,found?muted:RGB(160,40,60),500);
        if(pages()>1){
            box(520,22,44,38,RGB(234,228,255),28);
            box(733,22,44,38,RGB(234,228,255),28);
            text(L"‹",520,20,44,26,purple,600,true);
            text(L"›",733,20,44,26,purple,600,true);
            auto label=L"Страница "+std::to_wstring(focus/12+1)+L" из "+std::to_wstring(pages());
            text(label.c_str(),564,29,169,15,purple,600,true);
        }
        auto src=CreateCompatibleDC(dc);
        for(int i=first();i<end();++i){
            int x=24+slot(i)%4*191,y=86+slot(i)/4*153;
            bool active=i==selected,preview=i==focus;
            if(preview||active)box(x-3,y-3,185,147,active?purple:RGB(168,145,241),34);
            box(x,y,179,141,colors[i%12],30);
            Clip clip=variant(i,preview?black_walk:black_idle);
            int direction=i<6?clip.dirs*7/8:0;
            int id=clip.first+direction*clip.count+(preview?(tick*clip.count/16)%clip.count:0);
            double zoom=(i<6?.44:.58)*scale;
            auto& image=atlas.get(id,zoom);
            auto old=SelectObject(src,image.image);
            BLENDFUNCTION blend{AC_SRC_OVER,0,255,AC_SRC_ALPHA};
            AlphaBlend(dc,px(x+89)-image.width/2,px(y+54)-image.height/2,
                image.width,image.height,src,0,0,image.width,image.height,blend);
            SelectObject(src,old);
            text(petName(i),x,y+105,179,17,ink,650,true);
            if(active){
                box(x+146,y+9,24,24,purple,24);
                text(L"✓",x+146,y+9,24,15,RGB(255,255,255),700,true);
            }
        }
        DeleteDC(src);
        text(L"Tab — страницы     ·     Enter — выбрать     ·     F5 — перечитать коллекции     ·     Esc — закрыть",0,550,801,14,muted,400,true);
        BitBlt(target,0,0,r.right,r.bottom,dc,0,0,SRCCOPY);
        SelectObject(dc,prev);DeleteObject(buffer);DeleteDC(dc);
    }

    static LRESULT CALLBACK proc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
        if(msg==WM_NCCREATE)SetWindowLongPtr(w,GWLP_USERDATA,
            reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCT*>(lp)->lpCreateParams));
        auto g=reinterpret_cast<Gallery*>(GetWindowLongPtr(w,GWLP_USERDATA));
        if(g)switch(msg){
            case WM_ERASEBKGND:return 1;
            case WM_PAINT:{
                PAINTSTRUCT ps{};
                auto dc=BeginPaint(w,&ps);
                g->paint(w,dc);EndPaint(w,&ps);return 0;
            }
            case WM_TIMER:
                g->tick=(g->tick+1)%16;InvalidateRect(w,nullptr,FALSE);return 0;
            case WM_CHAR:
                if(wp==VK_BACK && !g->query.empty())g->query.pop_back();
                else if(wp>=32 && wp<=0xffff && g->query.size()<25)g->query+=wchar_t(wp);
                else return 0;
                g->search();return 0;
            case WM_MOUSEWHEEL:
                g->page(g->focus/12+(GET_WHEEL_DELTA_WPARAM(wp)>0?-1:1));return 0;
            case WM_MOUSEMOVE:case WM_LBUTTONUP:{
                int x=GET_X_LPARAM(lp),y=GET_Y_LPARAM(lp);
                if(msg==WM_LBUTTONUP&&y>=g->px(22)&&y<g->px(60)&&g->pages()>1){
                    if(x>=g->px(520)&&x<g->px(564)){g->page(g->focus/12-1);return 0;}
                    if(x>=g->px(733)&&x<g->px(777)){g->page(g->focus/12+1);return 0;}
                }
                int i=g->hit(GET_X_LPARAM(lp),GET_Y_LPARAM(lp));
                if(i>=0 && (g->query.empty()||msg==WM_LBUTTONUP)){
                    g->clearSearch();
                    if(g->focus!=i){g->focus=i;g->tick=0;}
                    if(msg==WM_LBUTTONUP)SendMessage(w,WM_KEYDOWN,VK_RETURN,0);
                }
                return 0;
            }
            case WM_KEYDOWN:
                if(wp==VK_F5){PostMessage(g->owner,WM_APP+5,0,0);return 0;}
                if(wp==VK_TAB||wp==VK_NEXT||wp==VK_PRIOR){
                    g->page(g->focus/12+(wp==VK_PRIOR||GetKeyState(VK_SHIFT)<0?-1:1));return 0;
                }
                if(wp==VK_ESCAPE){
                    if(g->query.empty())DestroyWindow(w);
                    else {g->clearSearch();InvalidateRect(w,nullptr,FALSE);}
                    return 0;
                }
                if(wp==VK_RETURN||(wp==VK_SPACE&&g->query.empty())){
                    if(!g->found)return 0;
                    PostMessage(g->owner,choosePet,g->focus,0);DestroyWindow(w);return 0;
                }
                if(wp>=VK_LEFT&&wp<=VK_DOWN){
                    g->clearSearch();
                    int delta=wp==VK_LEFT?-1:wp==VK_RIGHT?1:wp==VK_UP?-4:4;
                    int n=slot(g->focus);
                    do{n=(n+12+delta)%12;}while(g->first()+n>=g->end());
                    g->focus=g->petAt(n);g->tick=0;
                    InvalidateRect(w,nullptr,FALSE);return 0;
                }
                break;
            case WM_DESTROY:g->window=nullptr;PostMessage(g->owner,WM_APP+3,0,0);return 0;
        }
        return DefWindowProc(w,msg,wp,lp);
    }
};
