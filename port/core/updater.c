#define _CRT_SECURE_NO_WARNINGS 1
#include "updater.h"
#ifndef HMBTN_BUILD_ID
#define HMBTN_BUILD_ID "dev"
#endif
#ifdef _WIN32
#include <windows.h>
#include <winhttp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#pragma comment(lib,"winhttp.lib")
#define RELEASE_API L"https://api.github.com/repos/Nafars24/BTN-ZF/releases/tags/latest"

static bool http_get(const wchar_t *url,char **out,size_t *size,FILE *file)
{
    URL_COMPONENTS u={0};wchar_t host[256]={0},path[2048]={0};
    u.dwStructSize=sizeof(u);u.lpszHostName=host;u.dwHostNameLength=255;u.lpszUrlPath=path;u.dwUrlPathLength=2047;
    if(!WinHttpCrackUrl(url,0,0,&u)) return false;
    HINTERNET session=WinHttpOpen(L"BackToNatureReborn-updater",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,NULL,NULL,0);
    if(!session) return false;
    WinHttpSetTimeouts(session,4000,4000,8000,30000);
    HINTERNET connection=WinHttpConnect(session,host,u.nPort,0);
    HINTERNET request=connection ? WinHttpOpenRequest(connection,L"GET",path,NULL,NULL,NULL,u.nScheme==INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0) : NULL;
    bool ok=false;
    if(request && WinHttpAddRequestHeaders(request,L"Accept: application/vnd.github+json\r\n",(DWORD)-1,WINHTTP_ADDREQ_FLAG_ADD)
        && WinHttpSendRequest(request,WINHTTP_NO_ADDITIONAL_HEADERS,0,NULL,0,0,0) && WinHttpReceiveResponse(request,NULL)) {
        DWORD status=0,len=sizeof(status);
        WinHttpQueryHeaders(request,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,NULL,&status,&len,NULL);
        if(status==200) {
            ok=true;size_t cap=0,used=0;char *buf=NULL;
            for(;;) {
                DWORD n=0;
                if(!WinHttpQueryDataAvailable(request,&n)) { ok=false;break; }
                if(!n) break;
                char chunk[16384];if(n>sizeof(chunk)) n=sizeof(chunk);
                DWORD got=0;if(!WinHttpReadData(request,chunk,n,&got)) { ok=false;break; }
                if(file) { if(fwrite(chunk,1,got,file)!=got) { ok=false;break; } }
                else {
                    if(used+got+1>cap) { cap=(used+got+1)*2;char *g=realloc(buf,cap);if(!g) { ok=false;break; }buf=g; }
                    memcpy(buf+used,chunk,got);used+=got;
                    if(used>1<<20) { ok=false;break; }
                }
            }
            if(!file) { if(ok && buf) { buf[used]=0;*out=buf;if(size) *size=used; } else free(buf); }
        }
    }
    if(request) WinHttpCloseHandle(request);
    if(connection) WinHttpCloseHandle(connection);
    WinHttpCloseHandle(session);
    return ok;
}
static bool find_after(const char *text,const char *key,char *out,size_t size,const char *stop)
{
    const char *p=strstr(text,key);if(!p) return false;
    p+=strlen(key);size_t n=strcspn(p,stop);
    if(!n || n>=size) return false;
    memcpy(out,p,n);out[n]=0;return true;
}
bool hmbtn_updater_check_and_install(void)
{
    if(!strcmp(HMBTN_BUILD_ID,"dev") || getenv("HMBTN_NO_UPDATE")) return false;
    char *json=NULL;
    if(!http_get(RELEASE_API,&json,NULL,NULL) || !json) return false;
    char latest[64]={0};
    const bool have=find_after(json,"Build: ",latest,sizeof(latest)," .\\\"\r\n");
    free(json);
    if(!have || strlen(latest)<7 || !strcmp(latest,HMBTN_BUILD_ID)) return false;
    if(MessageBoxA(NULL,"A new version of Back To Nature Reborn is available.\n\nUpdate now? The game will restart. Your saves and game data are kept.",
        "Back To Nature Reborn - Update",MB_YESNO|MB_ICONINFORMATION|MB_SETFOREGROUND)!=IDYES) return false;
    wchar_t tmp[MAX_PATH];GetTempPathW(MAX_PATH,tmp);
    wchar_t installer[MAX_PATH+64];swprintf(installer,MAX_PATH+64,L"%lsBackToNatureReborn-update.exe",tmp);
    FILE *f=_wfopen(installer,L"wb");
    bool ok=f && http_get(L"https://github.com/Nafars24/BTN-ZF/releases/download/latest/BackToNatureReborn-windows-x64-setup.exe",NULL,NULL,f);
    if(f) fclose(f);
    if(!ok) { MessageBoxA(NULL,"The update could not be downloaded. The game will start normally.","Back To Nature Reborn - Update",MB_OK|MB_ICONWARNING);return false; }
    wchar_t exe[MAX_PATH];GetModuleFileNameW(NULL,exe,MAX_PATH);
    wchar_t cmd[4*MAX_PATH];
    swprintf(cmd,4*MAX_PATH,L"cmd.exe /c \"timeout /t 2 /nobreak >nul & \"%ls\" /S & start \"\" \"%ls\"\"",installer,exe);
    STARTUPINFOW si={0};si.cb=sizeof(si);si.dwFlags=STARTF_USESHOWWINDOW;si.wShowWindow=SW_HIDE;
    PROCESS_INFORMATION pi={0};
    if(!CreateProcessW(NULL,cmd,NULL,NULL,FALSE,CREATE_NO_WINDOW|DETACHED_PROCESS,NULL,NULL,&si,&pi)) return false;
    CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
    return true;
}
#else
bool hmbtn_updater_check_and_install(void) { return false; }
#endif
