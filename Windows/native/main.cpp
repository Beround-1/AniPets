#define NOMINMAX
#include <windows.h>
#include <shellapi.h>
#include <shellscalingapi.h>
#include <chrono>
#include <string>
#include <fstream>
#include <random>
#include "graphics.h"
#include "laser.h"
#include "gallery.h"

constexpr double pi=3.141592653589793, tau=2*pi, interval=1./60;
double now(){
    using namespace std::chrono;
    static auto start=steady_clock::now();
    return duration<double>(steady_clock::now()-start).count();
}
struct Pet {
    Atlas atlas;
    Layer cat,yarn;
    HMONITOR screen=nullptr;
    RECT area{};
    double dpi=1,x=0,y=0,angle=-pi/4,phase=0,lastMove=0,actionTime=-10;
    double ballX=0,ballY=0,vx=0,vy=0,spin=0,released=-10,wake=-10;
    double lastTurn=-10;
    int direction=0,turns=0;
    int size=78;
    int index=0;
    bool drag=false;
    POINT last{};
    Clip action{};
    double duration=0;

    void play(Clip clip,double seconds,double t){
        action=clip;duration=seconds;actionTime=t;lastMove=t;wake=-10;
    }
    void drop(double t){
        if(!drag)return;
        drag=false; released=t; lastMove=t;
    }
    static int frame(Clip c,double yaw,double progress){
        int d=(int(std::round(yaw*c.dirs/tau))%c.dirs+c.dirs)%c.dirs;
        return c.first+d*c.count+std::clamp(int(progress*c.count),0,c.count-1);
    }
    double render(POINT p,double t,double dt){
        auto monitor=MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST);
        bool changed=monitor!=screen;
        if(changed){
            screen=monitor;
            MONITORINFO info{};info.cbSize=sizeof(info);
            GetMonitorInfo(screen,&info);area=info.rcMonitor;
            UINT a=96,b=96;GetDpiForMonitor(screen,MDT_EFFECTIVE_DPI,&a,&b);
            dpi=a/96.;
        }
        double s=dpi*size/100.;
        if(changed){
            x=p.x+36*s;y=p.y-10*s;last=p;lastMove=t;
            released=-10;vx=vy=0;
        }
        double dx=p.x-last.x,dy=p.y-last.y;
        if(dx||dy){
            if(t-lastMove>4.4)wake=t;
            lastMove=t;
            if(!drag && std::abs(dx)>6*dpi){
                int sign=dx>0?1:-1;
                if(sign!=direction){
                    turns=t-lastTurn<.19?turns+1:1;
                    direction=sign;lastTurn=t;
                    if(turns>=6 && t-actionTime>2){
                        play(black_spinFall,2.2,t);turns=0;
                    }
                }
            }
        }
        last=p;
        double quiet=t-lastMove;
        double ax=p.x-x,ay=p.y-y;
        double dist=std::hypot(ax,ay);
        double desired=angle;
        if(dist>6*s)desired=std::atan2(ax,ay/.55);
        if(quiet>.35&&!drag)desired=-pi/4;
        angle=std::remainder(angle+std::clamp(std::remainder(desired-angle,tau),-14*dt,14*dt),tau);
        double gap=(drag?48:36)*s;
        double tx=p.x-gap*std::sin(angle),ty=p.y-gap*.42*std::cos(angle);
        tx=std::clamp(tx,area.left+32*s,area.right-32*s);
        ty=std::clamp(ty,area.top+80*s,area.bottom-12*s);
        double speed=std::hypot(tx-x,ty-y)/s;
        double follow=1-std::exp(-dt*(drag?28:15));
        x+=(tx-x)*follow;y+=(ty-y)*follow;
        if(speed<.3){x=tx;y=ty;}
        Clip clip=black_idle;
        double progress=std::fmod(t/4,1.),hz=60;
        if(drag){
            clip=black_stretch;progress=std::fmod(t/2.8,1.);
        }else if(t-actionTime<duration){
            clip=action;progress=(t-actionTime)/duration;
        }else if(t-wake<.32 && speed<45){
            clip=black_wake;progress=(t-wake)/.32;
        }else if(quiet>=4.4){
            clip=black_sleep;progress=std::fmod((quiet-4.4)/3.6,1.);hz=10;
        }else if(quiet>=2.3){
            clip=black_lieDown;progress=(quiet-2.3)/2.1;hz=20;
        }else if(quiet>=1.1){
            clip=black_sit;progress=(quiet-1.1)/4;hz=12;
        }else if(speed>2.5){
            clip=speed>20?black_run:black_walk;
            phase=std::fmod(phase+dt*(speed>20?2.27:1.39),1.);
            progress=phase;
        }else if(quiet>.85)hz=15;
        int id=frame(variant(index,clip),index>=6?angle-pi/2:angle,progress);
        cat.show(atlas,id,s/2,x,y);
        if(drag || t-released<.9){
            if(drag){
                vx=std::clamp(.65*vx+.35*dx/dt,-1100*s,1100*s);
                vy=std::clamp(.65*vy+.35*dy/dt,-1100*s,1100*s);
                ballX=p.x;ballY=p.y+16*s;
            }else{
                vx*=std::exp(-5*dt);vy*=std::exp(-5*dt);
                ballX+=vx*dt;ballY+=vy*dt;
            }
            spin=std::fmod(spin+std::hypot(vx,vy)*dt/(tau*17*s),1.);
            int alpha=drag?255:int(255*std::min(1.,(.9-t+released)*2));
            yarn.show(atlas,frame(ball,0,spin),s/2,ballX,ballY,alpha);
            hz=60;
        }else yarn.hide();
        return 1/hz;
    }
};

struct App {
    Pet pet;
    Gallery gallery;
    Laser laser;
    NOTIFYICONDATA tray{};
    HWND control=nullptr;
    HANDLE timer=nullptr;
    UINT taskbar=RegisterWindowMessage(L"TaskbarCreated");
    bool paused=false,held=false,dirty=true,quit=false,benchmark=false,failed=false;
    POINT down{};
    bool nativePointer=false;
    std::filesystem::path prefs,packFolder;
    void tip(){
        swprintf_s(tray.szTip,L"AniPets · %.56ls%ls",petName(pet.index),paused?L" · пауза":L"");
        Shell_NotifyIcon(NIM_MODIFY,&tray);
    }
    void settings(bool save){
        if(save){
            auto temp=prefs;temp+=L".tmp";
            std::ofstream file(temp);
            file<<keyAt(pet.index)<<"\n"<<pet.size<<"\n"<<nativePointer<<"\n";
            file.close();
            if(!file || !MoveFileEx(temp.c_str(),prefs.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
                MessageBox(control,L"Не удалось сохранить настройки.",L"AniPets",MB_ICONWARNING);
            tip();
        }else{
            std::ifstream file(prefs);
            std::string coat;int s;
            if(file>>coat>>s){
                for(int i=0;i<petCount;++i)if(coat==keyAt(i))pet.index=i;
                if(s==55||s==78||s==116||s==150)pet.size=s;
                int useNative=0;
                if(file>>useNative)nativePointer=useNative==1;
            }
        }
    }
    void pause(){
        paused=!paused;held=pet.drag=false;
        if(paused){
            laser.set(0);pet.cat.hide();pet.yarn.hide();
            CancelWaitableTimer(timer);
        }else{
            pet.screen=nullptr;dirty=true;
        }
        tip();
    }
    void update(bool manual){
        wchar_t path[MAX_PATH]{};
        if(GetModuleFileName(nullptr,path,MAX_PATH)>=MAX_PATH)return;
        std::wstring exe(path);
        exe.resize(exe.rfind(L'\\')+1);
        // Earlier installations keep the original executable and updater names.
        exe+=_wcsicmp(std::filesystem::path(path).filename().c_str(),L"CatCursor.exe")==0
            ?L"CatCursor.Update.exe":L"AniPets.Update.exe";
        std::wstring cmd=L"\""+exe+L"\" "+std::to_wstring(GetCurrentProcessId())+
            L" "+std::to_wstring(reinterpret_cast<uintptr_t>(control))+(manual?L" manual":L" auto");
        STARTUPINFO si{};si.cb=sizeof(si);
        PROCESS_INFORMATION pi{};
        if(CreateProcess(exe.c_str(),cmd.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,&si,&pi)){
            CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
        }else if(manual){
            MessageBox(control,L"Не удалось запустить модуль обновлений.",L"AniPets",MB_ICONERROR);
        }
    }
    void refreshPacks(){
        const std::string key=keyAt(pet.index);
        int skipped=loadPacks(packFolder);
        if(skipped<0){
            MessageBox(gallery.window,L"Не удалось прочитать папку коллекций.",L"AniPets",MB_ICONWARNING);
            return;
        }
        pet.index=0;
        for(int i=0;i<petCount;++i)if(key==keyAt(i))pet.index=i;
        pet.atlas.invalidate();gallery.atlas.invalidate();
        gallery.selected=gallery.focus=pet.index;
        gallery.clearSearch();
        pet.cat.hide();pet.screen=nullptr;dirty=true;tip();
        openGallery();
        if(gallery.window)InvalidateRect(gallery.window,nullptr,FALSE);
        if(skipped){
            auto message=L"Пропущено пакетов: "+std::to_wstring(skipped)+
                L". Проверьте формат, размер и повторяющиеся имена персонажей.";
            MessageBox(gallery.window,message.c_str(),L"AniPets",MB_ICONWARNING);
        }
    }
    void menu(){
        HMENU m=CreatePopupMenu();
        auto add=[&](UINT id,const wchar_t* name,bool on=false){
            AppendMenu(m,MF_STRING|(on?MF_CHECKED:0),id,name);
        };
        add(1,L"Галерея AniPets…");
        SetMenuDefaultItem(m,1,FALSE);
        add(6,L"Случайный питомец");
        add(7,L"Открыть папку коллекций");
        add(9,L"Обновить коллекции");
        AppendMenu(m,MF_SEPARATOR,0,nullptr);
        HMENU sizes=CreatePopupMenu();
        for(auto [id,title]:{std::pair{55,L"Маленький"},std::pair{78,L"Средний"},
                            std::pair{116,L"Большой"},std::pair{150,L"Очень большой"}})
            AppendMenu(sizes,MF_STRING|(pet.size==id?MF_CHECKED:0),id,title);
        AppendMenu(m,MF_POPUP,reinterpret_cast<UINT_PTR>(sizes),L"Размер питомца");
        add(8,L"Оставить указатель Windows",nativePointer);
        AppendMenu(m,MF_SEPARATOR,0,nullptr);
        add(5,L"Проверить обновления…");
        add(3,paused?L"Возобновить":L"Приостановить и вернуть системный указатель");add(4,L"Выход");
        POINT p{};GetCursorPos(&p);SetForegroundWindow(control);
        int id=TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,0,control,nullptr);
        DestroyMenu(m);PostMessage(control,WM_NULL,0,0);
        if(id==5)update(true);
        if(id==9)refreshPacks();
        if(id==3)pause();
        if(id==4)quit=true;
        if(id==1)openGallery();
        if(id==6){
            static std::mt19937 rng(static_cast<unsigned>(GetTickCount64()));
            pet.index=(pet.index+std::uniform_int_distribution<int>(1,petCount-1)(rng))%petCount;
            if(gallery.window)DestroyWindow(gallery.window);
            pet.screen=nullptr;settings(true);
        }
        if(id==7){
            std::error_code ec;std::filesystem::create_directories(packFolder,ec);
            if(ec || reinterpret_cast<INT_PTR>(ShellExecute(control,L"open",packFolder.c_str(),nullptr,nullptr,SW_SHOW))<=32)
                MessageBox(control,L"Не удалось открыть папку коллекций.",L"AniPets",MB_ICONWARNING);
        }
        if(id==8){
            nativePointer=!nativePointer;
            if(nativePointer)laser.set(0);
            settings(true);
        }
        if(id==55||id==78||id==116||id==150){pet.size=id;settings(true);}
        dirty=true;
    }
    void openGallery(){
        gallery.open(control,pet.index);
        if(gallery.window){
            laser.set(0);held=pet.drag=false;pet.cat.hide();pet.yarn.hide();
            CancelWaitableTimer(timer);
        }
    }
    void input(HRAWINPUT h){
        if(paused||benchmark||gallery.window)return;
        RAWINPUT ri{};UINT len=sizeof(ri);
        if(GetRawInputData(h,RID_INPUT,&ri,&len,sizeof(RAWINPUTHEADER))==UINT(-1))return;
        auto& m=ri.data.mouse;
        auto f=m.usButtonFlags;
        if(!f&&!m.lLastX&&!m.lLastY)return;
        dirty=true;
        if(!f)return;
        double t=now();
        if(f&RI_MOUSE_LEFT_BUTTON_DOWN){
            GetCursorPos(&down);held=true;pet.play(black_pawLeft,.42,t);
        }
        if(f&RI_MOUSE_LEFT_BUTTON_UP){held=false;pet.drop(t);if(!nativePointer)laser.set(1);}
        if(f&RI_MOUSE_RIGHT_BUTTON_DOWN)pet.play(black_pawRight,.42,t);
        if(f&RI_MOUSE_MIDDLE_BUTTON_DOWN)pet.play(black_pawBoth,.52,t);
        if(f&(RI_MOUSE_WHEEL|RI_MOUSE_HWHEEL)){
            if(pet.action.first!=black_roll.first || t-pet.actionTime>=.64)
                pet.play(black_roll,.64,t);
        }
    }
    static LRESULT CALLBACK proc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
        auto self=reinterpret_cast<App*>(GetWindowLongPtr(w,GWLP_USERDATA));
        if(self)try{
            if(msg==choosePet && wp<WPARAM(petCount)){
                self->pet.index=int(wp);self->settings(true);
            }
            if(msg==WM_APP+3){self->pet.screen=nullptr;self->dirty=true;}
            if(msg==WM_APP+4 && w==self->control)self->openGallery();
            if(msg==WM_APP+5 && w==self->control)self->refreshPacks();
            if(msg==WM_TIMER && wp==1)self->update(false);
            if(msg==WM_INPUT)self->input(reinterpret_cast<HRAWINPUT>(lp));
            if(msg==WM_DISPLAYCHANGE || (msg==WM_DPICHANGED && w==self->control))
                self->pet.screen=nullptr;
            if(msg==WM_APP+1){
                if(lp==WM_RBUTTONUP)self->menu();
                if(lp==WM_LBUTTONDBLCLK)self->pause();
            }
            if(msg==self->taskbar&&!self->benchmark)Shell_NotifyIcon(NIM_ADD,&self->tray);
            if(msg==WM_CLOSE||msg==WM_ENDSESSION){self->quit=true;return 0;}
        }catch(...){self->failed=self->quit=true;}
        return DefWindowProc(w,msg,wp,lp);
    }
    void init(HINSTANCE instance){
        pet.atlas.init();
        WNDCLASS cls{};
        cls.lpfnWndProc=proc;cls.hInstance=instance;cls.lpszClassName=L"CatCursor.Native";
        check(RegisterClass(&cls)!=0);
        auto window=[&](DWORD extra){
            HWND w=CreateWindowEx(WS_EX_TOOLWINDOW|extra,cls.lpszClassName,L"AniPets",
                WS_POPUP,0,0,1,1,nullptr,nullptr,instance,nullptr);
            check(w!=nullptr);
            SetWindowLongPtr(w,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(this));
            return w;
        };
        control=window(0);
        DWORD overlay=WS_EX_NOACTIVATE|WS_EX_TRANSPARENT|WS_EX_LAYERED|WS_EX_TOPMOST;
        pet.cat.hwnd=window(overlay);pet.yarn.hwnd=window(overlay);
        timer=CreateWaitableTimerEx(nullptr,nullptr,CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,TIMER_ALL_ACCESS);
        if(!timer)timer=CreateWaitableTimer(nullptr,FALSE,nullptr);
        check(timer!=nullptr);
        wchar_t folder[MAX_PATH]{};
        auto length=GetEnvironmentVariable(L"LOCALAPPDATA",folder,MAX_PATH);
        check(length>0 && length<MAX_PATH);
        auto home=std::filesystem::path(folder)/L"AniPets";
        packFolder=home/L"Packs";
        prefs=home/L"preferences.txt";
        std::error_code ec;
        std::filesystem::create_directories(home,ec);
        if(!std::filesystem::exists(prefs,ec)){
            auto old=home.parent_path()/L"CatCursor"/L"preferences.txt";
            std::filesystem::copy_file(old,prefs,std::filesystem::copy_options::skip_existing,ec);
        }
        loadPacks(packFolder);
        settings(false);
        if(benchmark)return;
        laser.init();
        RAWINPUTDEVICE mouse{1,2,RIDEV_INPUTSINK,control};
        check(RegisterRawInputDevices(&mouse,1,sizeof(mouse))!=FALSE);
        tray.cbSize=sizeof(tray);tray.hWnd=control;tray.uID=1;
        tray.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP;tray.uCallbackMessage=WM_APP+1;
        tray.hIcon=LoadIcon(instance,MAKEINTRESOURCE(101));
        wcscpy_s(tray.szTip,L"AniPets");
        check(Shell_NotifyIcon(NIM_ADD,&tray)!=FALSE);
        tip();
        SetTimer(control,1,6*60*60*1000,nullptr);
        update(false);
    }
    ~App(){
        laser.set(0);
        if(tray.hWnd)Shell_NotifyIcon(NIM_DELETE,&tray);
        if(timer)CloseHandle(timer);
        for(auto w:{pet.cat.hwnd,pet.yarn.hwnd,control})if(w)DestroyWindow(w);
    }
    void run(){
        double last=-1,deadline=0,armed=-1,shortest=1;
        int total=0;
        HANDLE waits[]{timer,laser.guard};
        int count=benchmark?1:2;
        double start=now();
        while(!quit){
            MSG msg;
            for(int i=0;i<64 && PeekMessage(&msg,nullptr,0,0,PM_REMOVE);++i){
                TranslateMessage(&msg);DispatchMessage(&msg);
            }
            if(quit)break;
            double t=now();
            if(!paused&&!gallery.window){
                if(dirty){deadline=std::min(deadline,last+interval);dirty=false;}
                if(t>=deadline && t-last>=interval){
                    POINT p=pet.last;GetCursorPos(&p);
                    if(benchmark){
                        double u=t-start;
                        if(u>=10){
                            std::ofstream out("benchmark.txt");
                            out<<"seconds "<<u<<" frames "<<total<<" fps "<<total/u<<" minimum_interval_ms "<<shortest*1000<<"\n";
                            check(shortest>=interval && total>0);break;
                        }
                        p={LONG(700+350*sin(u*4)),LONG(600+210*sin(u*6))};
                        pet.drag=u>=3&&u<6;
                        if(u>=6&&pet.released<0)pet.released=t;
                        pet.index=int(u*petCount/10)%petCount;
                        if(u>=8&&pet.actionTime<0)pet.play(black_roll,.64,t);
                    }else{
                        if(held && !(GetAsyncKeyState(VK_LBUTTON)&0x8000)){
                            held=false;pet.drop(t);
                        }
                        if(held && std::hypot(p.x-down.x,p.y-down.y)>=3)pet.drag=true;
                    }
                    double dt=std::clamp(t-last,.001,.1);
                    double period=pet.render(p,t,dt);
                    if(!benchmark&&!nativePointer)laser.set(pet.drag?2:1);
                    if(total)shortest=std::min(shortest,t-last);
                    ++total;last=t;deadline=t+std::max(interval,period);
                }
                // Never catch up with a burst after a missed deadline.
                if(armed!=deadline){
                    LARGE_INTEGER due;
                    due.QuadPart=-std::max(1LL,(long long)std::ceil((deadline-now())*1e7));
                    check(SetWaitableTimer(timer,&due,0,nullptr,nullptr,FALSE)!=FALSE);
                    armed=deadline;
                }
            }else armed=-1;
            DWORD result=MsgWaitForMultipleObjectsEx(count,waits,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
            if(result==WAIT_OBJECT_0)armed=-1;
            check(result!=WAIT_FAILED && (benchmark || result!=WAIT_OBJECT_0+1));
        }
        check(!failed);
    }
};

int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,LPWSTR args,int){
    if(!wcsncmp(args,L"--guard ",8))return guardMain(args);
    if(!wcscmp(args,L"--restore"))return restoreScheme()?0:1;
    HANDLE single=CreateMutex(nullptr,FALSE,L"Local\\CatCursor.Windows");
    if(!single)return 2;
    if(GetLastError()==ERROR_ALREADY_EXISTS){
        if(!*args||!wcscmp(args,L"--gallery")){
            HWND w=nullptr;
            while((w=FindWindowEx(nullptr,w,L"CatCursor.Native",L"AniPets"))){
                if(GetWindowLongPtr(w,GWL_EXSTYLE)&WS_EX_LAYERED)continue;
                DWORD pid=0;GetWindowThreadProcessId(w,&pid);AllowSetForegroundWindow(pid);
                PostMessage(w,WM_APP+4,0,0);break;
            }
        }
        CloseHandle(single);return 2;
    }
    if(FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)))return 1;
    int code=0;
    try{
        App app;
        app.benchmark=!wcscmp(args,L"--benchmark");
        app.init(instance);
        if(!wcscmp(args,L"--gallery"))app.openGallery();
        app.run();
    }catch(...){
        code=1;
        if(!*args)MessageBox(nullptr,L"Не удалось запустить AniPets. Программа попыталась восстановить системные указатели.",L"AniPets",MB_ICONERROR);
    }
    CoUninitialize();CloseHandle(single);return code;
}
