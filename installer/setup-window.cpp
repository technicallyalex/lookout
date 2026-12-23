// SPDX-License-Identifier: GPL-2.0-or-later
#include "setup-window.hpp"

#include <objidl.h>
#include <gdiplus.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <optional>
#include <utility>

using namespace Gdiplus;
namespace fs = std::filesystem;
namespace {
constexpr int Width = 600;
constexpr int Height = 462;
constexpr int Primary = 1001;
constexpr int Secondary = 1002;
constexpr int Heading = 1003;
constexpr int Body = 1004;
constexpr int Detail = 1005;
constexpr int MotionLayer = 1006;
constexpr int Art = 201;
constexpr int LightWordmark = 202;
constexpr int DarkWordmark = 203;
constexpr int LightMark = 204;
constexpr int DarkMark = 205;
constexpr UINT_PTR AnimationTimer = 1;
constexpr int PageAnimationMs = 280;
constexpr int ActivityAnimationMs = 280;
constexpr int SweepMs = 1900;
const RectF progressTrack(123,354,354,5);
const RectF headingBox(38, 169, 524, 43);
const RectF bodyBox(62, 215, 476, 70);
const RectF detailBox(60, 297, 480, 42);
const RectF primaryBox(246, 355, 224, 48);
const RectF secondaryBox(130, 355, 104, 48);
const RectF soloPrimaryBox(217, 355, 166, 48);
constexpr CLSID pngEncoder{0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};

#define LOOKOUT_WIDE_TEXT_(x) L##x
#define LOOKOUT_WIDE_TEXT(x) LOOKOUT_WIDE_TEXT_(x)
constexpr auto Version = LOOKOUT_WIDE_TEXT(LOOKOUT_SETUP_VERSION);

Color hex(DWORD rgb) {return Color(255,BYTE(rgb>>16),BYTE(rgb>>8),BYTE(rgb));}
Color blend(Color background,Color foreground,float amount) {
    const auto mix=[amount](BYTE a,BYTE b){return BYTE(std::lround(a+(b-a)*amount));};
    return Color(mix(background.GetAlpha(),foreground.GetAlpha()),mix(background.GetRed(),foreground.GetRed()),
        mix(background.GetGreen(),foreground.GetGreen()),mix(background.GetBlue(),foreground.GetBlue()));
}
float ease(float progress) {
    const float t=std::clamp(progress,0.f,1.f);
    return t*t*(3.f-2.f*t);
}
Color systemColor(int role) {
    const auto rgb=GetSysColor(role);
    return Color(255,GetRValue(rgb),GetGValue(rgb),GetBValue(rgb));
}

struct Palette {
    Color paper,ink,muted,rule,field,hover,accent,accentInk,accentHover,pressed,focus,disabled;
};

Palette palette(bool dark,bool highContrast) {
    if(highContrast) {
        const auto ink=systemColor(COLOR_WINDOWTEXT),paper=systemColor(COLOR_WINDOW);
        const auto accent=systemColor(COLOR_HIGHLIGHT);
        return {paper,ink,ink,ink,paper,paper,accent,systemColor(COLOR_HIGHLIGHTTEXT),
            accent,accent,ink,systemColor(COLOR_GRAYTEXT)};
    }
    if(dark)return {hex(0x191f28),hex(0xf1f5fa),hex(0xb4c3d5),hex(0x354354),hex(0x253140),
        hex(0x324257),hex(0xadd1fc),hex(0x13263c),hex(0xc2defe),hex(0x8db7ee),
        hex(0xc4e0ff),hex(0x8e9dad)};
    return {hex(0xf7f8fb),hex(0x1c2c40),hex(0x485c72),hex(0xc9d4e1),hex(0xeaf0f7),
        hex(0xdfeaf6),hex(0x235893),hex(0xffffff),hex(0x2f68a5),hex(0x184777),
        hex(0x1b5590),hex(0x596b7d)};
}

enum class Phase { Ready, Blocked, Waiting, Installing, Complete, Error };

struct Page {
    Phase phase=Phase::Ready;
    std::wstring heading,body,detail,primary,secondary;
    int step=0;
    bool busy() const {return phase==Phase::Waiting || phase==Phase::Installing;}
};

Page welcome(bool upgrade,bool blocked) {
    if(blocked)return {Phase::Blocked,L"Close OBS to continue",
        L"Stop any recording, stream or replay buffer, then close OBS Studio. Setup will be ready when OBS closes.",
        L"Your OBS scenes and lookout preferences stay in place.",upgrade?L"Update lookout":L"Install lookout",L"Cancel"};
    return {Phase::Ready,upgrade?L"Update lookout for OBS":L"Install lookout for OBS",
        upgrade?L"OBS Studio must be closed while setup replaces the plugin files.":
        L"See your OBS preview, stats and alerts while you play. Setup installs the plugin for OBS Studio.",
        L"Your OBS scenes and lookout preferences stay in place.",upgrade?L"Update lookout":L"Install lookout",L"Cancel"};
}
Page waitingPage(bool restarting) {
    return {Phase::Waiting,restarting?L"Restarting OBS for the update":L"Waiting for OBS to close",
        restarting?L"lookout will finish the update and reopen OBS Studio.":L"Close OBS Studio when you are ready. Setup will continue automatically.",
        L"Your settings are preserved."};
}
Page working(int step,const std::wstring &message) {
    return {Phase::Installing,L"Installing lookout",L"Keep OBS Studio closed while setup updates the plugin.",
        message,{}, {},step};
}
Page finished(bool success,const std::wstring &message) {
    return {success?Phase::Complete:Phase::Error,success?L"lookout is ready":L"Setup needs your attention",
        message,success?L"Customize your panels in Tools → lookout Settings.":L"",success?L"Done":L"Close"};
}

void roundedPath(GraphicsPath &shape,const RectF &box,float radius) {
    const float d=2*radius,x=box.X,y=box.Y,r=box.GetRight(),b=box.GetBottom();
    shape.AddArc(x,y,d,d,180,90);shape.AddArc(r-d,y,d,d,270,90);
    shape.AddArc(r-d,b-d,d,d,0,90);shape.AddArc(x,b-d,d,d,90,90);shape.CloseFigure();
}

void rounded(Graphics &g,const RectF &box,float radius,Color fill,Color outline=Color(0,0,0,0),float stroke=1) {
    GraphicsPath shape;
    roundedPath(shape,box,radius);
    SolidBrush brush(fill);
    g.FillPath(&brush,&shape);
    if(outline.GetAlpha()) {Pen pen(outline,stroke);g.DrawPath(&pen,&shape);}
}

void text(Graphics &g,const std::wstring &value,const RectF &box,float size,Color color,
          bool bold=false,StringAlignment align=StringAlignmentCenter) {
    Font font(L"Segoe UI",size,bold?FontStyleBold:FontStyleRegular,UnitPixel);
    SolidBrush brush(color);
    StringFormat format;
    format.SetAlignment(align);
    format.SetLineAlignment(StringAlignmentCenter);
    format.SetTrimming(StringTrimmingEllipsisWord);
    format.SetFormatFlags(StringFormatFlagsLineLimit);
    g.DrawString(value.c_str(),static_cast<INT>(value.size()),&font,box,&format,&brush);
}

class Artworks {
public:
    explicit Artworks(HINSTANCE instance) {
        GdiplusStartupInput input;
        GdiplusStartup(&token_,&input,nullptr);
        for(size_t i=0;i<images_.size();++i) {
            constexpr std::array ids{LightWordmark,DarkWordmark,LightMark,DarkMark};
            const auto resource=FindResourceW(instance,MAKEINTRESOURCEW(ids[i]),RT_RCDATA);
            if(!resource)continue;
            const DWORD size=SizeofResource(instance,resource);
            const auto data=LockResource(LoadResource(instance,resource));
            if(!data || !size)continue;
            const auto memory=GlobalAlloc(GMEM_MOVEABLE,size);
            if(!memory)continue;
            auto *bytes=GlobalLock(memory);
            if(!bytes){GlobalFree(memory);continue;}
            std::memcpy(bytes,data,size);
            GlobalUnlock(memory);
            if(FAILED(CreateStreamOnHGlobal(memory,TRUE,&streams_[i]))) {GlobalFree(memory);continue;}
            images_[i].reset(Image::FromStream(streams_[i]));
        }
    }
    ~Artworks() {
        for(auto &image:images_)image.reset();
        for(auto *stream:streams_)if(stream)stream->Release();
        if(token_)GdiplusShutdown(token_);
    }
    void draw(Graphics &g,bool dark,bool highContrast,const Palette &p) const {
        const auto &badge=images_[dark?3:2];
        if(badge)g.DrawImage(badge.get(),RectF(258,29,84,84));
        const auto &word=images_[dark?1:0];
        if(word && word->GetLastStatus()==Ok && !highContrast) {
            const float height=141.0f*word->GetHeight()/word->GetWidth();
            g.DrawImage(word.get(),RectF(229.5f,124,141,height));
        } else text(g,L"lookout",RectF(100,117,400,48),32,p.ink,true);
    }
private:
    ULONG_PTR token_=0;
    std::array<IStream*,4> streams_{};
    std::array<std::unique_ptr<Image>,4> images_;
};

void paintButton(Graphics &g,const RectF &box,const Palette &p,const std::wstring &label,
                 bool primary,bool disabled,bool hover,bool pressed,bool focus) {
    const auto fill=primary && !disabled?(pressed?p.pressed:hover?p.accentHover:p.accent):
        (hover && !disabled?p.hover:p.field);
    const auto ink=disabled?p.disabled:primary?p.accentInk:p.ink;
    rounded(g,box,8,fill,focus?p.focus:primary && !disabled?Color(0,0,0,0):p.rule,focus?2.f:1.f);
    text(g,label,box,15,ink,primary);
}

void paintLabel(Graphics &g,int id,const RectF &box,const Page &page,const Palette &p) {
    if(id==Heading)text(g,page.heading,box,28,p.ink,true);
    if(id==Body)text(g,page.body,box,16,p.ink);
    if(id==Detail)text(g,page.detail,box,14,page.phase==Phase::Installing?p.ink:p.muted);
}

void paintProgress(Graphics &g,const Page &page,const Palette &p,int tick,bool animate) {
    const auto &track=progressTrack;
    rounded(g,track,2.5f,p.field,p.rule);
    if(page.phase==Phase::Waiting) {
        const float cycle=float(tick%SweepMs)/SweepMs;
        const float position=animate?0.5f-0.5f*std::cos(cycle*6.2831853f):0.5f;
        rounded(g,RectF(track.X+position*284,track.Y,70,track.Height),2.5f,p.accent);
        return;
    }
    const RectF fill(track.X,track.Y,track.Width*std::clamp(page.step,1,4)/4,track.Height);
    rounded(g,fill,2.5f,p.accent);
    if(!animate)return;
    const float width=std::min(106.f,fill.Width*0.75f);
    const float left=fill.X-width+(fill.Width+width)*float(tick%SweepMs)/SweepMs;
    const RectF band(left,fill.Y,width,fill.Height);
    const auto highlight=blend(p.accent,hex(0xffffff),0.42f);
    LinearGradientBrush gradient(band,p.accent,p.accent,LinearGradientModeHorizontal);
    const Color colors[]{p.accent,highlight,p.accent};
    const REAL positions[]{0.f,0.5f,1.f};
    gradient.SetInterpolationColors(colors,positions,3);
    GraphicsPath shape;
    roundedPath(shape,fill,2.5f);
    const auto state=g.Save();
    g.SetClip(band);
    g.FillPath(&gradient,&shape);
    g.Restore(state);
}

void paint(Graphics &g,const Artworks &art,const Page &page,const Palette &p,
           bool dark,bool highContrast,int tick,bool animate) {
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    g.Clear(p.paper);
    art.draw(g,dark,highContrast,p);
    const RectF divider(130,289,340,1);
    if(page.busy()) {
        paintProgress(g,page,p,tick,animate);
    } else {
        SolidBrush rule(p.rule);
        g.FillRectangle(&rule,divider);
    }
    text(g,Version,RectF(335,427,229,21),12,p.muted,false,StringAlignmentFar);
}

COLORREF colorRef(Color color) {return RGB(color.GetRed(),color.GetGreen(),color.GetBlue());}

// Paint in physical pixels before copying to a native window or control DC.
// This also works when Windows supplies an offset DC for WM_PRINT.
class Raster {
public:
    Raster(HDC target,int width,int height):width(width),height(height) {
        if(width<=0 || height<=0)return;
        dc=CreateCompatibleDC(target);
        if(!dc)return;
        BITMAPINFO info{};
        info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth=width;
        info.bmiHeader.biHeight=-height;
        info.bmiHeader.biPlanes=1;
        info.bmiHeader.biBitCount=32;
        info.bmiHeader.biCompression=BI_RGB;
        pixels=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
        if(pixels)previous=SelectObject(dc,pixels);
    }
    ~Raster() {
        if(previous)SelectObject(dc,previous);
        if(pixels)DeleteObject(pixels);
        if(dc)DeleteDC(dc);
    }
    Raster(const Raster &)=delete;
    Raster &operator=(const Raster &)=delete;
    explicit operator bool() const {return previous!=nullptr;}
    Bitmap bitmap() const {return Bitmap(width,height,width*4,PixelFormat32bppRGB,static_cast<BYTE*>(bits));}
    void copyTo(HDC target,int x,int y) const {
        BitBlt(target,x,y,width,height,dc,0,0,SRCCOPY);
    }

    HDC dc=nullptr;
private:
    int width,height;
    void *bits=nullptr;
    HBITMAP pixels=nullptr;
    HGDIOBJ previous=nullptr;
};

bool systemDark() {
    DWORD light=1,size=sizeof(light);
    RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                 L"AppsUseLightTheme",RRF_RT_REG_DWORD,nullptr,&light,&size);
    return light==0;
}
bool systemContrast() {
    HIGHCONTRASTW contrast{sizeof(contrast)};
    return SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(contrast),&contrast,0) &&
        (contrast.dwFlags&HCF_HIGHCONTRASTON);
}
}

struct SetupWindow::Impl {
    HINSTANCE instance;
    bool enabled;
    HWND window=nullptr,primary=nullptr,secondary=nullptr,motionLayer=nullptr;
    std::array<HWND,3> labels{};
    std::unique_ptr<Artworks> art;
    Page page;
    bool dark=false,highContrast=false,animate=true,closed=false,accepted=false;
    UINT dpi=96;
    float scale=1.f;
    ULONGLONG progressStarted=GetTickCount64();
    std::optional<ULONGLONG> previewClock;
    struct Transition {
        ULONGLONG started;
        bool activityOnly;
        Page from;
        std::unique_ptr<Raster> outgoing,incoming;
    };
    std::optional<Transition> transition;

    Impl(HINSTANCE instance,bool enabled):instance(instance),enabled(enabled){}
    ~Impl(){if(window)DestroyWindow(window);}

    int px(float value) const {return static_cast<int>(std::lround(value*scale));}
    ULONGLONG now() const {return previewClock?*previewClock:GetTickCount64();}
    float transitionTime() const {
        if(!transition)return 1.f;
        const int duration=transition->activityOnly?ActivityAnimationMs:PageAnimationMs;
        return std::min(1.f,float(now()-transition->started)/duration);
    }
    void finishTransition() {
        if(!transition)return;
        transition.reset();
        ShowWindow(motionLayer,SW_HIDE);
        InvalidateRect(window,nullptr,FALSE);
    }
    void syncAnimation() {
        if(animate && (transition || page.busy()) && IsWindowVisible(window))
            SetTimer(window,AnimationTimer,transition?16:33,nullptr);
        else KillTimer(window,AnimationTimer);
    }
    void advanceAnimation() {
        if(transition) {
            if(transitionTime()>=1.f) {
                finishTransition();
                syncAnimation();
            } else InvalidateRect(motionLayer,nullptr,FALSE);
        }
        if(page.busy()) {
            const RECT track{px(progressTrack.X)-2,px(progressTrack.Y)-2,
                px(progressTrack.GetRight())+2,px(progressTrack.GetBottom())+2};
            InvalidateRect(window,&track,FALSE);
        }
    }
    void move(HWND control,const RectF &box) const {
        if(control)MoveWindow(control,px(box.X),px(box.Y),px(box.Width),px(box.Height),TRUE);
    }
    void layout() {
        move(primary,page.secondary.empty()?soloPrimaryBox:primaryBox);
        move(secondary,secondaryBox);
        move(labels[0],headingBox);move(labels[1],bodyBox);move(labels[2],detailBox);
    }
    void theme() {
        dark=systemDark();
        highContrast=systemContrast();
        BOOL clientAnimation=TRUE;
        SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&clientAnimation,0);
        animate=clientAnimation!=FALSE && !highContrast;
        const BOOL captionDark=dark && !highContrast;
        DwmSetWindowAttribute(window,DWMWA_USE_IMMERSIVE_DARK_MODE,&captionDark,sizeof(captionDark));
        const auto colors=palette(dark,highContrast);
        const COLORREF caption=highContrast?DWMWA_COLOR_DEFAULT:colorRef(colors.paper);
        const COLORREF captionInk=highContrast?DWMWA_COLOR_DEFAULT:colorRef(colors.ink);
        const COLORREF border=highContrast?DWMWA_COLOR_DEFAULT:colorRef(colors.rule);
        DwmSetWindowAttribute(window,DWMWA_CAPTION_COLOR,&caption,sizeof(caption));
        DwmSetWindowAttribute(window,DWMWA_TEXT_COLOR,&captionInk,sizeof(captionInk));
        DwmSetWindowAttribute(window,DWMWA_BORDER_COLOR,&border,sizeof(border));
    }
    void fit(const RECT &work,const RECT *suggested=nullptr) {
        RECT frame{};
        AdjustWindowRectExForDpi(&frame,static_cast<DWORD>(GetWindowLongPtrW(window,GWL_STYLE)),FALSE,
            static_cast<DWORD>(GetWindowLongPtrW(window,GWL_EXSTYLE)),dpi);
        const int horizontalFrame=frame.right-frame.left,verticalFrame=frame.bottom-frame.top;
        const int availableWidth=work.right-work.left,availableHeight=work.bottom-work.top;
        scale=std::max(.1f,std::min({dpi/96.f,(availableWidth-horizontalFrame)/float(Width),
            (availableHeight-verticalFrame)/float(Height)}));
        const int width=px(Width)+horizontalFrame,height=px(Height)+verticalFrame;
        const int x=suggested?std::clamp(suggested->left,work.left,std::max(work.left,work.right-width)):
            work.left+(availableWidth-width)/2;
        const int y=suggested?std::clamp(suggested->top,work.top,std::max(work.top,work.bottom-height)):
            work.top+(availableHeight-height)/2;
        SetWindowPos(window,nullptr,x,y,width,height,SWP_NOZORDER|SWP_NOACTIVATE);
    }
    bool open(bool foreground,bool visible=true) {
        if(window)return true;
        if(!enabled && visible)return false;
        art=std::make_unique<Artworks>(instance);
        WNDCLASSW type{};
        type.lpfnWndProc=procedure;
        type.hInstance=instance;
        type.lpszClassName=L"LookoutSetupWindow";
        type.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(Art));
        type.hCursor=LoadCursorW(nullptr,IDC_ARROW);
        RegisterClassW(&type);
        constexpr DWORD style=WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX|WS_CLIPCHILDREN;
        POINT pointer{};
        GetCursorPos(&pointer);
        MONITORINFO monitor{sizeof(monitor)};
        if(!GetMonitorInfoW(MonitorFromPoint(pointer,MONITOR_DEFAULTTOPRIMARY),&monitor))
            monitor.rcWork={0,0,GetSystemMetrics(SM_CXSCREEN),GetSystemMetrics(SM_CYSCREEN)};
        dpi=GetDpiForSystem();
        window=CreateWindowExW(WS_EX_CONTROLPARENT,type.lpszClassName,L"lookout Setup",style,
            monitor.rcWork.left,monitor.rcWork.top,Width,Height,nullptr,nullptr,instance,this);
        if(!window)return false;
        dpi=GetDpiForWindow(window);
        fit(monitor.rcWork);
        primary=child(L"BUTTON",BS_OWNERDRAW|WS_TABSTOP,Primary);
        secondary=child(L"BUTTON",BS_OWNERDRAW|WS_TABSTOP,Secondary);
        SetWindowSubclass(primary,buttonProcedure,1,0);
        SetWindowSubclass(secondary,buttonProcedure,1,0);
        for(int i=0;i<3;++i)labels[i]=child(L"STATIC",SS_OWNERDRAW,Heading+i);
        motionLayer=child(L"STATIC",SS_OWNERDRAW,MotionLayer);
        if(motionLayer)SetWindowSubclass(motionLayer,motionProcedure,1,0);
        layout();
        theme();
        refresh();
        if(visible)ShowWindow(window,foreground?SW_SHOWNORMAL:SW_SHOWNOACTIVATE);
        syncAnimation();
        return true;
    }
    HWND child(const wchar_t *kind,DWORD style,int id) {
        return CreateWindowExW(0,kind,L"",WS_CHILD|WS_CLIPSIBLINGS|style,0,0,1,1,
            window,reinterpret_cast<HMENU>(INT_PTR(id)),instance,nullptr);
    }
    void refresh() {
        if(!window)return;
        layout();
        const auto buttons=std::array{std::pair{primary,&page.primary},std::pair{secondary,&page.secondary}};
        for(const auto &[control,label]:buttons)if(control) {
            SetWindowTextW(control,label->c_str());
            EnableWindow(control,control!=primary || page.phase!=Phase::Blocked);
            ShowWindow(control,label->empty()?SW_HIDE:SW_SHOWNA);
            InvalidateRect(control,nullptr,FALSE);
        }
        const std::array<const std::wstring*,3> strings{&page.heading,&page.body,&page.detail};
        for(size_t i=0;i<labels.size();++i)if(labels[i]) {
            SetWindowTextW(labels[i],strings[i]->c_str());
            ShowWindow(labels[i],strings[i]->empty()?SW_HIDE:SW_SHOWNA);
            InvalidateRect(labels[i],nullptr,FALSE);
        }
        InvalidateRect(window,nullptr,FALSE);
        if(page.busy())EnableMenuItem(GetSystemMenu(window,FALSE),SC_CLOSE,MF_BYCOMMAND|MF_GRAYED);
        else EnableMenuItem(GetSystemMenu(window,FALSE),SC_CLOSE,MF_BYCOMMAND|MF_ENABLED);
    }
    void showPage(Page value,bool foreground=false) {
        const bool changed=page.phase!=value.phase;
        const bool activity=!changed && page.phase==Phase::Installing && value.detail!=page.detail;
        const bool canTransition=motionLayer && animate && (IsWindowVisible(window)||previewClock);
        std::unique_ptr<Raster> outgoing;
        if(changed || activity) {
            finishTransition();
            if(canTransition)outgoing=renderPage();
        }
        if(value.busy() && !page.busy())progressStarted=now();
        auto previous=std::move(page);
        page=std::move(value);
        if(!window)open(foreground);
        refresh();
        if(outgoing) {
            if(auto incoming=renderPage()) {
                transition.emplace(Transition{now(),activity,std::move(previous),std::move(outgoing),std::move(incoming)});
                const auto bounds=motionBounds();
                SetWindowPos(motionLayer,HWND_TOP,0,bounds.top,bounds.right,bounds.bottom-bounds.top,
                    SWP_NOACTIVATE|SWP_SHOWWINDOW);
                InvalidateRect(motionLayer,nullptr,FALSE);
            }
        }
        if(window && (changed || activity)) {
            syncAnimation();
            if(IsWindowVisible(window))
                RedrawWindow(window,nullptr,nullptr,RDW_UPDATENOW|RDW_ALLCHILDREN);
        }
        if(foreground && primary && IsWindowEnabled(primary))SetFocus(primary);
    }
    void accept() {
        if(page.phase==Phase::Ready)accepted=true;
        if(page.phase==Phase::Complete || page.phase==Phase::Error)closed=true;
    }
    void cancel(){if(!page.busy())closed=true;}
    void dispatch() {
        MSG message;
        while(PeekMessageW(&message,nullptr,0,0,PM_REMOVE)) {
            if(message.message==WM_QUIT){cancel();continue;}
            if(window && message.message==WM_KEYDOWN && message.wParam==VK_ESCAPE){cancel();continue;}
            if(window && message.message==WM_KEYDOWN && message.wParam==VK_RETURN) {
                if(GetFocus()==secondary)cancel();else accept();
                continue;
            }
            if(!window || !IsDialogMessageW(window,&message)){
                TranslateMessage(&message);
                DispatchMessageW(&message);
            }
        }
    }
    void paintClient(HDC dc) {
        if(!art)return;
        RECT rect{};
        GetClientRect(window,&rect);
        Raster surface(dc,rect.right,rect.bottom);
        if(!surface)return;
        {
            auto image=surface.bitmap();
            Graphics g(&image);
            g.ScaleTransform(scale,scale);
            paint(g,*art,page,palette(dark,highContrast),dark,highContrast,
                static_cast<int>((now()-progressStarted)%SweepMs),animate);
        }
        surface.copyTo(dc,0,0);
    }
    std::unique_ptr<Raster> renderPage() const {
        RECT rect{};
        GetClientRect(window,&rect);
        auto surface=std::make_unique<Raster>(nullptr,rect.right,rect.bottom);
        if(!*surface)return {};
        const auto target=reinterpret_cast<WPARAM>(surface->dc);
        SendMessageW(window,WM_PRINTCLIENT,target,PRF_CLIENT);
        const std::array controls{primary,secondary,labels[0],labels[1],labels[2]};
        for(const auto control:controls) {
            if(!(GetWindowLongPtrW(control,GWL_STYLE)&WS_VISIBLE))continue;
            RECT bounds{};
            GetClientRect(control,&bounds);
            POINT origin{};
            MapWindowPoints(control,window,&origin,1);
            const auto saved=SaveDC(surface->dc);
            if(!saved)return {};
            SetViewportOrgEx(surface->dc,origin.x,origin.y,nullptr);
            IntersectClipRect(surface->dc,0,0,bounds.right,bounds.bottom);
            SendMessageW(control,WM_PRINT,target,PRF_CLIENT|PRF_ERASEBKGND);
            RestoreDC(surface->dc,saved);
        }
        return surface;
    }
    RECT motionBounds() const {
        RECT bounds{};
        GetClientRect(window,&bounds);
        bounds.top=px(transition->activityOnly?286:161);
        bounds.bottom=px(transition->activityOnly?352:421);
        return bounds;
    }
    void paintTransition(HDC target) {
        if(!transition)return;
        const auto bounds=motionBounds();
        const int height=bounds.bottom-bounds.top;
        Raster frame(target,bounds.right,height);
        if(!frame)return;
        const auto p=palette(dark,highContrast);
        const auto background=CreateSolidBrush(colorRef(p.paper));
        const RECT layer{0,0,bounds.right,height};
        FillRect(frame.dc,&layer,background);
        DeleteObject(background);
        const auto t=transitionTime();
        const float exit=ease(t/.42f);
        const float enter=ease((t-.42f)/.58f);
        const float travel=transition->activityOnly?7.f:9.f;
        // Blend just the changing regions. All destinations remain real controls.
        const auto region=[&](float top,float bottom,float delay,bool shared){
            const int sourceY=px(top),regionHeight=px(bottom)-sourceY;
            const int targetY=sourceY-bounds.top;
            if(shared) {
                BitBlt(frame.dc,0,targetY,bounds.right,regionHeight,transition->incoming->dc,0,sourceY,SRCCOPY);
                return;
            }
            const float arrive=delay==0.f?enter:ease((t-delay)/.60f);
            const auto draw=[&](const Raster &source,int offset,float opacity){
                if(opacity<=0.f)return;
                const BLENDFUNCTION alpha{AC_SRC_OVER,0,static_cast<BYTE>(std::lround(opacity*255.f)),0};
                AlphaBlend(frame.dc,0,targetY+offset,bounds.right,regionHeight,source.dc,0,sourceY,
                    bounds.right,regionHeight,alpha);
            };
            draw(*transition->outgoing,-px(travel*exit),1.f-exit);
            draw(*transition->incoming,px(travel*(1.f-arrive)),arrive);
        };
        const auto &previous=transition->from;
        if(transition->activityOnly) {
            region(297,339,0.f,false);
        } else {
            region(168,212,.14f,previous.heading==page.heading);
            region(215,285,.14f,previous.body==page.body);
            region(286,342,.26f,previous.detail==page.detail && previous.busy()==page.busy());
            const bool sameActions=previous.primary==page.primary && previous.secondary==page.secondary &&
                (previous.phase==Phase::Blocked)==(page.phase==Phase::Blocked) &&
                previous.busy()==page.busy();
            region(352,404,.20f,sameActions);
        }
        frame.copyTo(target,0,0);
    }
    bool capture(const fs::path &file) {
        auto surface=renderPage();
        if(!surface)return false;
        if(transition) {
            const auto saved=SaveDC(surface->dc);
            if(!saved)return false;
            SetViewportOrgEx(surface->dc,0,motionBounds().top,nullptr);
            SendMessageW(motionLayer,WM_PRINT,reinterpret_cast<WPARAM>(surface->dc),PRF_CLIENT);
            RestoreDC(surface->dc,saved);
        }
        GdiFlush();
        auto image=surface->bitmap();
        return image.Save(file.c_str(),&pngEncoder,nullptr)==Ok;
    }
    static LRESULT CALLBACK motionProcedure(HWND hwnd,UINT message,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR) {
        if(message==WM_NCHITTEST)return HTTRANSPARENT;
        return DefSubclassProc(hwnd,message,w,l);
    }
    static LRESULT CALLBACK buttonProcedure(HWND hwnd,UINT message,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR) {
        if(message==WM_MOUSEMOVE && !GetPropW(hwnd,L"lookoutHovered")){
            TRACKMOUSEEVENT tracking{sizeof(tracking),TME_LEAVE,hwnd,0};
            if(TrackMouseEvent(&tracking))SetPropW(hwnd,L"lookoutHovered",reinterpret_cast<HANDLE>(1));
            InvalidateRect(hwnd,nullptr,FALSE);
        }
        if(message==WM_MOUSELEAVE){
            RemovePropW(hwnd,L"lookoutHovered");
            InvalidateRect(hwnd,nullptr,FALSE);
        }
        if(message==WM_NCDESTROY){
            RemovePropW(hwnd,L"lookoutHovered");
            RemoveWindowSubclass(hwnd,buttonProcedure,1);
        }
        return DefSubclassProc(hwnd,message,w,l);
    }
    static LRESULT CALLBACK procedure(HWND hwnd,UINT message,WPARAM w,LPARAM l) {
        if(message==WM_NCCREATE)
            SetWindowLongPtrW(hwnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(
                reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams));
        auto *self=reinterpret_cast<Impl*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
        if(!self)return DefWindowProcW(hwnd,message,w,l);
        switch(message) {
        case WM_CLOSE:self->cancel();return 0;
        case WM_COMMAND:
            if(HIWORD(w)==BN_CLICKED && LOWORD(w)==Primary)self->accept();
            if(HIWORD(w)==BN_CLICKED && LOWORD(w)==Secondary)self->cancel();
            return 0;
        case WM_DPICHANGED: {
            self->finishTransition();
            self->dpi=HIWORD(w);
            const auto *r=reinterpret_cast<const RECT*>(l);
            MONITORINFO monitor{sizeof(monitor)};
            if(GetMonitorInfoW(MonitorFromRect(r,MONITOR_DEFAULTTONEAREST),&monitor))self->fit(monitor.rcWork,r);
            self->layout();return 0;
        }
        case WM_SETTINGCHANGE:
        case WM_THEMECHANGED:
            self->finishTransition();self->theme();self->refresh();self->syncAnimation();return 0;
        case WM_TIMER:
            if(w==AnimationTimer){self->advanceAnimation();return 0;}
            break;
        case WM_ERASEBKGND:return 1;
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLORBTN:{
            const auto dc=reinterpret_cast<HDC>(w);
            const auto color=colorRef(palette(self->dark,self->highContrast).paper);
            SetBkColor(dc,color);
            SetDCBrushColor(dc,color);
            return reinterpret_cast<LRESULT>(GetStockObject(DC_BRUSH));
        }
        case WM_PAINT:{
            PAINTSTRUCT context{};
            const auto dc=BeginPaint(hwnd,&context);
            self->paintClient(dc);
            EndPaint(hwnd,&context);return 0;
        }
        case WM_PRINTCLIENT:
            self->paintClient(reinterpret_cast<HDC>(w));return 0;
        case WM_DRAWITEM:{
            const auto &item=*reinterpret_cast<const DRAWITEMSTRUCT*>(l);
            if(item.CtlID==MotionLayer) {
                self->paintTransition(item.hDC);
                return TRUE;
            }
            const auto p=palette(self->dark,self->highContrast);
            const int width=item.rcItem.right-item.rcItem.left;
            const int height=item.rcItem.bottom-item.rcItem.top;
            Raster control(item.hDC,width,height);
            if(!control)return FALSE;
            {
                auto image=control.bitmap();
                Graphics g(&image);
                g.Clear(p.paper);
                g.SetSmoothingMode(SmoothingModeAntiAlias);
                g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
                g.ScaleTransform(self->scale,self->scale);
                const RectF box(0,0,width/self->scale,height/self->scale);
                if(item.CtlID==Primary || item.CtlID==Secondary){
                    const bool hover=GetPropW(item.hwndItem,L"lookoutHovered")!=nullptr;
                    const auto &label=item.CtlID==Primary?self->page.primary:self->page.secondary;
                    paintButton(g,RectF(2,2,box.Width-4,box.Height-4),p,label,item.CtlID==Primary,
                        item.itemState&ODS_DISABLED,hover,item.itemState&ODS_SELECTED,item.itemState&ODS_FOCUS);
                } else paintLabel(g,item.CtlID,box,self->page,p);
            }
            control.copyTo(item.hDC,item.rcItem.left,item.rcItem.top);
            return TRUE;
        }
        }
        return DefWindowProcW(hwnd,message,w,l);
    }
};

SetupWindow::SetupWindow(HINSTANCE instance,bool enabled):impl_(std::make_unique<Impl>(instance,enabled)){}
SetupWindow::~SetupWindow()=default;

bool SetupWindow::confirm(bool upgrade,const std::function<bool()> &obsRunning) {
    if(!impl_->enabled)return true;
    bool blocked=obsRunning();
    impl_->showPage(welcome(upgrade,blocked),true);
    if(!impl_->window)return false;
    while(!impl_->closed){
        impl_->dispatch();
        if(impl_->closed)return false;
        const bool running=obsRunning();
        if(impl_->accepted && !running)return true;
        impl_->accepted=false;
        if(running!=blocked){blocked=running;impl_->showPage(welcome(upgrade,blocked));}
        if(!impl_->closed)MsgWaitForMultipleObjectsEx(0,nullptr,400,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
    }
    return false;
}

void SetupWindow::waiting(bool restarting){impl_->showPage(waitingPage(restarting));}
void SetupWindow::progress(int step,const std::wstring &message){impl_->showPage(working(step,message));}
DWORD SetupWindow::wait(HANDLE process,const std::function<void()> &update) {
    if(!impl_->window)return WaitForSingleObject(process,INFINITE);
    auto nextUpdate=GetTickCount64()+160;
    for(;;) {
        const auto now=GetTickCount64();
        const auto timeout=update?static_cast<DWORD>(nextUpdate>now?nextUpdate-now:0):INFINITE;
        const auto result=MsgWaitForMultipleObjectsEx(1,&process,timeout,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
        if(result==WAIT_OBJECT_0 || result==WAIT_FAILED)return result;
        impl_->dispatch();
        if(update && GetTickCount64()>=nextUpdate) {
            update();
            nextUpdate=GetTickCount64()+160;
        }
    }
}
void SetupWindow::finish(bool success,const std::wstring &message) {
    if(!impl_->enabled)return;
    impl_->showPage(finished(success,message));
    if(!impl_->window)return;
    SetFocus(impl_->primary);
    while(!impl_->closed){
        impl_->dispatch();
        if(!impl_->closed)MsgWaitForMultipleObjectsEx(0,nullptr,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
    }
}
bool SetupWindow::savePreviews(const fs::path &directory) {
    std::error_code error;
    fs::create_directories(directory,error);
    if(error)return false;
    if(!impl_->open(false,false))return false;
    impl_->animate=false;
    impl_->highContrast=false;
    const auto motionDirectory=directory/L"motion";
    fs::create_directories(motionDirectory,error);
    if(error)return false;
    const std::array states={
            std::pair{L"install",welcome(false,false)},std::pair{L"update",welcome(true,false)},
            std::pair{L"obs-open",welcome(true,true)},std::pair{L"waiting",waitingPage(false)},
            std::pair{L"progress",working(2,L"Copying and checking plugin files")},
            std::pair{L"complete",finished(true,L"Open OBS Studio and choose Docks → lookout. Your settings are preserved.")},
            std::pair{L"error",finished(false,L"OBS opened during installation. Close OBS, then run setup again.")}};
    RECT frame{};
    AdjustWindowRectExForDpi(&frame,static_cast<DWORD>(GetWindowLongPtrW(impl_->window,GWL_STYLE)),
        FALSE,static_cast<DWORD>(GetWindowLongPtrW(impl_->window,GWL_EXSTYLE)),GetDpiForWindow(impl_->window));
    for(float scale:{1.f,1.5f}) {
        impl_->scale=scale;
        SetWindowPos(impl_->window,nullptr,0,0,impl_->px(Width)+frame.right-frame.left,
            impl_->px(Height)+frame.bottom-frame.top,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
        for(bool dark:{false,true}) {
            impl_->dark=dark;
            const std::wstring suffix=std::wstring(dark?L"-dark":L"-light")+
                (scale==1.f?L".png":L"-150.png");
            for(const auto &[name,page]:states) {
                impl_->page=page;
                impl_->refresh();
                if(!impl_->capture(directory/(std::wstring(name)+suffix)))return false;
            }
            impl_->animate=true;
            impl_->previewClock=1000;
            impl_->showPage(working(2,L"Copying and checking plugin files"));
            for(const int elapsed:{0,65,170,PageAnimationMs,800,1150}) {
                impl_->previewClock=1000+elapsed;
                SendMessageW(impl_->window,WM_TIMER,AnimationTimer,0);
                if(!impl_->capture(motionDirectory/(L"progress-"+std::to_wstring(elapsed)+suffix)))return false;
            }
            impl_->showPage(working(3,L"Installing the plugin"));
            for(const int elapsed:{0,110,ActivityAnimationMs}) {
                impl_->previewClock=2150+elapsed;
                SendMessageW(impl_->window,WM_TIMER,AnimationTimer,0);
                if(!impl_->capture(motionDirectory/(L"activity-"+std::to_wstring(elapsed)+suffix)))return false;
            }
            impl_->showPage(finished(true,L"Open OBS Studio from your desktop."));
            for(const int elapsed:{0,110,230,PageAnimationMs}) {
                impl_->previewClock=2150+ActivityAnimationMs+elapsed;
                SendMessageW(impl_->window,WM_TIMER,AnimationTimer,0);
                if(!impl_->capture(motionDirectory/(L"complete-"+std::to_wstring(elapsed)+suffix)))return false;
            }
            if(impl_->transition || (GetWindowLongPtrW(impl_->motionLayer,GWL_STYLE)&WS_VISIBLE))return false;
            impl_->showPage(welcome(true,true));
            if(!impl_->transition)return false;
            impl_->showPage(welcome(true,false));
            if(!impl_->transition || impl_->transition->from.phase!=Phase::Blocked)return false;
            impl_->animate=false;
            impl_->finishTransition();
            impl_->showPage(finished(false,L"OBS opened during installation. Close OBS, then run setup again."));
            if(impl_->transition || (GetWindowLongPtrW(impl_->motionLayer,GWL_STYLE)&WS_VISIBLE))return false;
            if(!impl_->capture(motionDirectory/(L"reduced-motion"+suffix)))return false;
            impl_->previewClock.reset();
        }
    }
    return true;
}
