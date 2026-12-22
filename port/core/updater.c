#define _CRT_SECURE_NO_WARNINGS 1
#include "updater.h"
#ifndef HMBTN_BUILD_ID
#define HMBTN_BUILD_ID "dev"
#endif
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winhttp.h>
#include <commctrl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sha256.h"
#pragma comment(lib,"winhttp.lib")
#pragma comment(lib,"comctl32.lib")
#pragma comment(lib,"user32.lib")
#pragma comment(lib,"gdi32.lib")

#define RELEASE_API L"https://api.github.com/repos/Nafars24/BTN-ZF/releases/tags/latest"
#define COMMITS_API L"https://api.github.com/repos/Nafars24/BTN-ZF/commits?per_page=12"
#define DOWNLOAD_BASE L"https://github.com/Nafars24/BTN-ZF/releases/download/latest/"
#define INSTALLER_NAME "BackToNatureReborn-windows-x64-setup.exe"
#define INSTALLER_NAME_W L"BackToNatureReborn-windows-x64-setup.exe"
#define SUMS_NAME_W L"SHA256SUMS-windows.txt"
#define WM_APP_CHECKED (WM_APP+1)
#define WM_APP_DOWNLOADED (WM_APP+2)
#define ID_UPDATE 101
#define ID_LATER 102
#define ID_SKIP 103
#define TIMER_TICK 1

enum { ST_CHECKING,ST_FOUND,ST_DOWNLOADING,ST_DONE };

static struct {
    HWND wnd,title,status,notes,bar,b_update,b_later,b_skip;
    volatile LONG cancel;
    volatile LONG state;
    volatile LONG64 got,total;
    DWORD started;
    char latest[64];
    wchar_t notes_text[2048];
    wchar_t error[256];
    wchar_t installer[MAX_PATH+64];
    bool install;
    int marquee;
} g;

/* ---- HTTP -------------------------------------------------------------------------------- */
/* Downloads into memory (file==NULL, at most max_mem bytes) or into a file. */
static bool http_get(const wchar_t *url,int connect_ms,int receive_ms,char **out,size_t max_mem,FILE *file)
{
    URL_COMPONENTS u;wchar_t host[256]={0},path[2048]={0};
    memset(&u,0,sizeof(u));
    u.dwStructSize=sizeof(u);u.lpszHostName=host;u.dwHostNameLength=255;u.lpszUrlPath=path;u.dwUrlPathLength=2047;
    if(!WinHttpCrackUrl(url,0,0,&u)) return false;
    HINTERNET session=WinHttpOpen(L"BackToNatureReborn-updater",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,NULL,NULL,0);
    if(!session) return false;
    WinHttpSetTimeouts(session,connect_ms,connect_ms,connect_ms,receive_ms);
    HINTERNET connection=WinHttpConnect(session,host,u.nPort,0);
    HINTERNET request=connection ? WinHttpOpenRequest(connection,L"GET",path,NULL,NULL,NULL,u.nScheme==INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0) : NULL;
    bool ok=false;char *buf=NULL;size_t used=0,cap=0;
    if(request && WinHttpAddRequestHeaders(request,L"Accept: application/vnd.github+json\r\n",(DWORD)-1,WINHTTP_ADDREQ_FLAG_ADD)
        && WinHttpSendRequest(request,WINHTTP_NO_ADDITIONAL_HEADERS,0,NULL,0,0,0) && WinHttpReceiveResponse(request,NULL)) {
        DWORD status=0,len=sizeof(status);
        WinHttpQueryHeaders(request,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,WINHTTP_HEADER_NAME_BY_INDEX,&status,&len,WINHTTP_NO_HEADER_INDEX);
        if(status==200) {
            DWORD clen=0;len=sizeof(clen);
            if(WinHttpQueryHeaders(request,WINHTTP_QUERY_CONTENT_LENGTH|WINHTTP_QUERY_FLAG_NUMBER,WINHTTP_HEADER_NAME_BY_INDEX,&clen,&len,WINHTTP_NO_HEADER_INDEX)) g.total=clen;
            ok=true;
            static char chunk[65536];
            while(ok && !g.cancel) {
                DWORD n=0,got=0;
                if(!WinHttpQueryDataAvailable(request,&n)) { ok=false;break; }
                if(!n) break;
                if(n>sizeof(chunk)) n=sizeof(chunk);
                if(!WinHttpReadData(request,chunk,n,&got)) { ok=false;break; }
                g.got+=got;
                if(file) { if(fwrite(chunk,1,got,file)!=got) ok=false; }
                else {
                    if(used+got+1>max_mem) { ok=false;break; }
                    if(used+got+1>cap) { cap=(used+got+1)*2;char *b=(char*)realloc(buf,cap);if(!b) { ok=false;break; }buf=b; }
                    memcpy(buf+used,chunk,got);used+=got;
                }
            }
            if(g.cancel) ok=false;
        }
    }
    if(request) WinHttpCloseHandle(request);
    if(connection) WinHttpCloseHandle(connection);
    WinHttpCloseHandle(session);
    if(!file) {
        if(ok && buf) { buf[used]=0;*out=buf; }
        else { free(buf);ok=false; }
    }
    return ok;
}
static bool find_after(const char *text,const char *key,char *out,size_t size,const char *stop)
{
    const char *p=strstr(text,key);if(!p) return false;
    p+=strlen(key);size_t n=strcspn(p,stop);
    if(!n || n>=size) return false;
    memcpy(out,p,n);out[n]=0;return true;
}
/* First line of the newest commit messages (JSON "message":"..." fields) as a bullet list. */
static void build_notes(const char *json)
{
    wchar_t *w=g.notes_text;size_t room=sizeof(g.notes_text)/sizeof(w[0])-1;size_t used=0;int count=0;
    const char *p=json;
    while(count<8 && (p=strstr(p,"\"message\":\""))!=NULL) {
        p+=11;
        char line[200];size_t n=0;
        while(*p && *p!='"' && n<sizeof(line)-1) {
            if(*p=='\\') {
                if(p[1]=='n' || p[1]=='r') break;
                if(p[1]=='u') { p+=6;line[n++]='?';continue; }
                p++;if(!*p) break;
            }
            line[n++]=*p++;
        }
        line[n]=0;
        if(!n || !strncmp(line,"Merge",5)) continue;
        wchar_t wl[220];int m=MultiByteToWideChar(CP_UTF8,0,line,(int)n,wl+2,200);
        if(m<=0) continue;
        wl[0]=0x2022;wl[1]=' ';
        size_t need=(size_t)m+2+2;
        if(used+need>room) break;
        memcpy(w+used,wl,((size_t)m+2)*sizeof(wchar_t));used+=(size_t)m+2;
        w[used++]='\r';w[used++]='\n';count++;
        while(*p && *p!='"') { if(*p=='\\' && p[1]) p++;p++; }
    }
    w[used]=0;
}
static void skip_file_path(wchar_t *out,size_t count)
{
    const wchar_t *appdata=_wgetenv(L"APPDATA");
    if(!appdata) { out[0]=0;return; }
    wchar_t dir[MAX_PATH];
    swprintf(dir,MAX_PATH,L"%ls\\btnreborn",appdata);CreateDirectoryW(dir,NULL);
    swprintf(dir,MAX_PATH,L"%ls\\btnreborn\\BackToNatureReborn",appdata);CreateDirectoryW(dir,NULL);
    swprintf(out,count,L"%ls\\update_skip.txt",dir);
}
static bool is_skipped(const char *latest)
{
    wchar_t path[MAX_PATH+40];skip_file_path(path,MAX_PATH+40);
    if(!path[0]) return false;
    FILE *f=_wfopen(path,L"rb");if(!f) return false;
    char b[80]={0};size_t n=fread(b,1,sizeof(b)-1,f);fclose(f);b[n]=0;
    return !strncmp(b,latest,strlen(latest)) && strlen(latest)>=7;
}
static void remember_skip(const char *latest)
{
    wchar_t path[MAX_PATH+40];skip_file_path(path,MAX_PATH+40);
    if(!path[0]) return;
    FILE *f=_wfopen(path,L"wb");if(!f) return;
    fwrite(latest,1,strlen(latest),f);fclose(f);
}
static void fail(const wchar_t *msg) { swprintf(g.error,256,L"%ls",msg); }

/* ---- worker threads ---------------------------------------------------------------------- */
static DWORD WINAPI check_thread(LPVOID unused)
{
    (void)unused;
    char *json=NULL;bool found=false;
    if(http_get(RELEASE_API,3000,5000,&json,1<<20,NULL) && json) {
        char latest[64]={0};
        if(find_after(json,"Build: ",latest,sizeof(latest)," .\\\"\r\n") && strlen(latest)>=7 && strcmp(latest,HMBTN_BUILD_ID)!=0
            && !is_skipped(latest)) {
            memcpy(g.latest,latest,sizeof(g.latest));found=true;
        }
        free(json);json=NULL;
    }
    if(found) {
        g.notes_text[0]=0;
        if(http_get(COMMITS_API,3000,5000,&json,4<<20,NULL) && json) { build_notes(json);free(json); }
        if(!g.notes_text[0]) swprintf(g.notes_text,2048,L"Improvements and fixes. Your saves and game data are kept.");
    }
    PostMessageW(g.wnd,WM_APP_CHECKED,(WPARAM)(found && !g.cancel),0);
    return 0;
}
static bool file_sha256(const wchar_t *path,char hex[65])
{
    FILE *f=_wfopen(path,L"rb");if(!f) return false;
    HmbtnSHA256 s;hmbtn_sha256_init(&s);
    static unsigned char buf[65536];size_t n;
    while((n=fread(buf,1,sizeof(buf),f))>0) hmbtn_sha256_update(&s,buf,n);
    fclose(f);hmbtn_sha256_finish(&s,hex);return true;
}
static DWORD WINAPI download_thread(LPVOID unused)
{
    (void)unused;
    bool ok=false;g.error[0]=0;
    wchar_t tmp[MAX_PATH],part[MAX_PATH+80];
    GetTempPathW(MAX_PATH,tmp);
    swprintf(g.installer,MAX_PATH+64,L"%lsBackToNatureReborn-update.exe",tmp);
    swprintf(part,MAX_PATH+80,L"%ls.part",g.installer);
    g.got=0;g.total=0;
    FILE *f=_wfopen(part,L"wb");
    if(!f) fail(L"Could not write the update to the temporary folder.");
    else {
        ok=http_get(DOWNLOAD_BASE INSTALLER_NAME_W,8000,30000,NULL,0,f);
        fclose(f);
        if(!ok && !g.cancel) fail(L"The download failed. Check your internet connection and try again later.");
    }
    if(ok) {
        char *sums=NULL;char want[65]={0},have[65]={0};
        InterlockedExchange64(&g.total,0);
        bool got_sums=http_get(DOWNLOAD_BASE SUMS_NAME_W,8000,15000,&sums,1<<16,NULL) && sums;
        const char *line=got_sums ? strstr(sums,INSTALLER_NAME) : NULL;
        if(line) {
            while(line>sums && line[-1]!='\n') line--;
            memcpy(want,line,64);want[64]=0;
        }
        if(!want[0] || !file_sha256(part,have) || _strnicmp(want,have,64)!=0) {
            ok=false;fail(L"The downloaded update could not be verified, so it was discarded.");
        }
        free(sums);
    }
    if(ok && !MoveFileExW(part,g.installer,MOVEFILE_REPLACE_EXISTING)) { ok=false;fail(L"Could not prepare the downloaded update."); }
    if(!ok) DeleteFileW(part);
    PostMessageW(g.wnd,WM_APP_DOWNLOADED,(WPARAM)ok,0);
    return 0;
}

/* ---- install ----------------------------------------------------------------------------- */
static bool start_install(void)
{
    wchar_t exe[MAX_PATH],tmp[MAX_PATH],script[MAX_PATH+40];
    GetModuleFileNameW(NULL,exe,MAX_PATH);GetTempPathW(MAX_PATH,tmp);
    swprintf(script,MAX_PATH+40,L"%lsbtnreborn-update.cmd",tmp);
    wchar_t body[4*MAX_PATH];
    swprintf(body,4*MAX_PATH,
        L"@echo off\r\nping -n 4 127.0.0.1 >nul\r\n\"%ls\" /S\r\nstart \"\" \"%ls\"\r\ndel \"%ls\" >nul 2>nul\r\n(goto) 2>nul & del \"%%~f0\"\r\n",
        g.installer,exe,g.installer);
    static char utf8[12*MAX_PATH];
    int n=WideCharToMultiByte(CP_UTF8,0,body,-1,utf8,(int)sizeof(utf8),NULL,NULL);
    if(n<=1) return false;
    FILE *f=_wfopen(script,L"wb");if(!f) return false;
    const char *bom="\xEF\xBB\xBF";
    bool ok=fwrite(bom,1,3,f)==3 && fprintf(f,"chcp 65001 >nul\r\n")>0 && fwrite(utf8,1,(size_t)n-1,f)==(size_t)n-1;
    fclose(f);
    if(!ok) return false;
    wchar_t cmd[3*MAX_PATH];
    swprintf(cmd,3*MAX_PATH,L"cmd.exe /d /c \"\"%ls\"\"",script);
    STARTUPINFOW si;PROCESS_INFORMATION pi;memset(&si,0,sizeof(si));memset(&pi,0,sizeof(pi));
    si.cb=sizeof(si);si.dwFlags=STARTF_USESHOWWINDOW;si.wShowWindow=SW_HIDE;
    if(!CreateProcessW(NULL,cmd,NULL,NULL,FALSE,CREATE_NO_WINDOW,NULL,NULL,&si,&pi)) return false;
    CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
    return true;
}

/* ---- window ------------------------------------------------------------------------------ */
static HWND make_child(const wchar_t *cls,const wchar_t *text,DWORD style,int x,int y,int w,int h,int id)
{
    HWND c=CreateWindowExW(0,cls,text,WS_CHILD|WS_VISIBLE|style,x,y,w,h,g.wnd,(HMENU)(INT_PTR)id,GetModuleHandleW(NULL),NULL);
    SendMessageW(c,WM_SETFONT,(WPARAM)GetStockObject(DEFAULT_GUI_FONT),TRUE);
    return c;
}
static void set_text(HWND c,const wchar_t *t) { SetWindowTextW(c,t); }
static void show_found(void)
{
    wchar_t line[200];
    swprintf(line,200,L"Installed build: %.7hs     New build: %.7hs",HMBTN_BUILD_ID,g.latest);
    set_text(g.title,L"A new version is available");
    set_text(g.status,line);
    set_text(g.notes,g.notes_text);
    ShowWindow(g.notes,SW_SHOW);ShowWindow(g.bar,SW_HIDE);
    ShowWindow(g.b_update,SW_SHOW);ShowWindow(g.b_skip,SW_SHOW);
    set_text(g.b_later,L"Later");
    ShowWindow(g.wnd,SW_SHOWNORMAL);SetForegroundWindow(g.wnd);
}
static void begin_download(void)
{
    g.state=ST_DOWNLOADING;g.cancel=0;g.got=0;g.total=0;
    set_text(g.title,L"Downloading update...");set_text(g.status,L"Starting download...");
    ShowWindow(g.notes,SW_HIDE);ShowWindow(g.b_update,SW_HIDE);ShowWindow(g.b_skip,SW_HIDE);
    set_text(g.b_later,L"Cancel");ShowWindow(g.bar,SW_SHOW);
    SendMessageW(g.bar,PBM_SETRANGE32,0,1000);SendMessageW(g.bar,PBM_SETPOS,0,0);
    HANDLE t=CreateThread(NULL,0,download_thread,NULL,0,NULL);
    if(t) CloseHandle(t);
    else { fail(L"Could not start the download.");PostMessageW(g.wnd,WM_APP_DOWNLOADED,0,0); }
}
static void tick(void)
{
    if(g.state==ST_CHECKING) {
        if(GetTickCount()-g.started>700 && !IsWindowVisible(g.wnd)) ShowWindow(g.wnd,SW_SHOWNOACTIVATE);
        g.marquee=(g.marquee+30)%1000;SendMessageW(g.bar,PBM_SETPOS,(WPARAM)g.marquee,0);
    } else if(g.state==ST_DOWNLOADING) {
        LONG64 got=g.got,total=g.total;wchar_t line[160];
        if(total>0) {
            SendMessageW(g.bar,PBM_SETPOS,(WPARAM)(got*1000/total),0);
            swprintf(line,160,L"%.1f of %.1f MB  (%d%%)",(double)got/1048576.0,(double)total/1048576.0,(int)(got*100/total));
        } else {
            g.marquee=(g.marquee+30)%1000;SendMessageW(g.bar,PBM_SETPOS,(WPARAM)g.marquee,0);
            swprintf(line,160,L"%.1f MB downloaded",(double)got/1048576.0);
        }
        set_text(g.status,line);
    }
}
static LRESULT CALLBACK wnd_proc(HWND h,UINT msg,WPARAM wp,LPARAM lp)
{
    switch(msg) {
    case WM_TIMER: tick();return 0;
    case WM_COMMAND:
        switch(LOWORD(wp)) {
        case ID_UPDATE: begin_download();break;
        case ID_SKIP: remember_skip(g.latest);DestroyWindow(h);break;
        case ID_LATER:
            if(g.state==ST_DOWNLOADING) { g.cancel=1;set_text(g.status,L"Cancelling..."); }
            else DestroyWindow(h);
            break;
        default: break;
        }
        return 0;
    case WM_CLOSE:
        if(g.state==ST_DOWNLOADING) { g.cancel=1;set_text(g.status,L"Cancelling..."); }
        else if(g.state==ST_FOUND) DestroyWindow(h);
        else { g.cancel=1;ShowWindow(h,SW_HIDE); }
        return 0;
    case WM_APP_CHECKED:
        if(!wp) { DestroyWindow(h);return 0; }
        g.state=ST_FOUND;show_found();return 0;
    case WM_APP_DOWNLOADED:
        g.state=ST_DONE;
        if(wp) {
            set_text(g.title,L"Installing...");set_text(g.status,L"The game will restart in a moment.");
            if(start_install()) g.install=true;
            else MessageBoxW(h,L"Could not start the installer. The game will start normally.",L"Back To Nature Reborn - Update",MB_OK|MB_ICONWARNING);
        } else if(g.error[0]) {
            ShowWindow(h,SW_HIDE);
            MessageBoxW(NULL,g.error,L"Back To Nature Reborn - Update",MB_OK|MB_ICONWARNING|MB_SETFOREGROUND);
        }
        DestroyWindow(h);return 0;
    case WM_DESTROY: KillTimer(h,TIMER_TICK);PostQuitMessage(0);return 0;
    default: break;
    }
    return DefWindowProcW(h,msg,wp,lp);
}

bool hmbtn_updater_check_and_install(void)
{
    if(!strcmp(HMBTN_BUILD_ID,"dev") || getenv("HMBTN_NO_UPDATE")) return false;
    INITCOMMONCONTROLSEX icc;icc.dwSize=sizeof(icc);icc.dwICC=ICC_PROGRESS_CLASS;InitCommonControlsEx(&icc);
    HINSTANCE inst=GetModuleHandleW(NULL);
    WNDCLASSEXW wc;memset(&wc,0,sizeof(wc));
    wc.cbSize=sizeof(wc);wc.lpfnWndProc=wnd_proc;wc.hInstance=inst;wc.lpszClassName=L"BtnRebornUpdater";
    wc.hCursor=LoadCursorW(NULL,MAKEINTRESOURCEW(32512));wc.hbrBackground=(HBRUSH)(COLOR_BTNFACE+1);
    wc.hIcon=LoadIconW(inst,MAKEINTRESOURCEW(1));
    if(!RegisterClassExW(&wc)) return false;
    const int cw=460,ch=250;
    RECT r={0,0,cw,ch};AdjustWindowRect(&r,WS_CAPTION|WS_SYSMENU,FALSE);
    int sx=GetSystemMetrics(SM_CXSCREEN),sy=GetSystemMetrics(SM_CYSCREEN);
    memset(&g,0,sizeof(g));
    g.wnd=CreateWindowExW(WS_EX_TOPMOST,wc.lpszClassName,L"Back To Nature Reborn - Update",WS_CAPTION|WS_SYSMENU,
        (sx-(r.right-r.left))/2,(sy-(r.bottom-r.top))/2,r.right-r.left,r.bottom-r.top,NULL,NULL,inst,NULL);
    if(!g.wnd) return false;
    g.title=make_child(L"STATIC",L"Checking for updates...",SS_LEFT,16,14,cw-32,20,0);
    {
        LOGFONTW lf;HFONT base=(HFONT)GetStockObject(DEFAULT_GUI_FONT);
        if(GetObjectW(base,sizeof(lf),&lf)) { lf.lfHeight=lf.lfHeight*5/4;lf.lfWeight=FW_BOLD;SendMessageW(g.title,WM_SETFONT,(WPARAM)CreateFontIndirectW(&lf),TRUE); }
    }
    g.status=make_child(L"STATIC",L"Please wait a moment.",SS_LEFT,16,42,cw-32,18,0);
    g.notes=make_child(L"EDIT",L"",ES_MULTILINE|ES_READONLY|ES_AUTOVSCROLL|WS_VSCROLL|WS_BORDER,16,70,cw-32,100,0);
    ShowWindow(g.notes,SW_HIDE);
    g.bar=make_child(PROGRESS_CLASSW,L"",PBS_SMOOTH,16,184,cw-32,16,0);
    SendMessageW(g.bar,PBM_SETRANGE32,0,1000);
    g.b_update=make_child(L"BUTTON",L"Update now",BS_DEFPUSHBUTTON|WS_TABSTOP,cw-16-110-8-80-8-120,212,110,26,ID_UPDATE);
    g.b_later=make_child(L"BUTTON",L"Later",WS_TABSTOP,cw-16-80-8-120,212,80,26,ID_LATER);
    g.b_skip=make_child(L"BUTTON",L"Skip this version",WS_TABSTOP,cw-16-120,212,120,26,ID_SKIP);
    ShowWindow(g.b_update,SW_HIDE);ShowWindow(g.b_skip,SW_HIDE);
    g.started=GetTickCount();g.state=ST_CHECKING;
    SetTimer(g.wnd,TIMER_TICK,100,NULL);
    HANDLE t=CreateThread(NULL,0,check_thread,NULL,0,NULL);
    if(!t) { DestroyWindow(g.wnd);return false; }
    CloseHandle(t);
    MSG m;
    while(GetMessageW(&m,NULL,0,0)>0) {
        if(!IsDialogMessageW(g.wnd,&m)) { TranslateMessage(&m);DispatchMessageW(&m); }
    }
    return g.install;
}
#else
bool hmbtn_updater_check_and_install(void) { return false; }
#endif
