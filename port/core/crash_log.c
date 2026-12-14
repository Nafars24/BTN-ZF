#define _CRT_SECURE_NO_WARNINGS 1
#include "crash_log.h"
#ifdef _WIN32
#include <windows.h>
#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>
#include <SDL3/SDL.h>
static char log_path[1024];
static FILE *run_log;
static void SDLCALL log_to_file(void *userdata,int category,SDL_LogPriority priority,const char *message)
{
    (void)userdata;(void)category;(void)priority;
    if(run_log) { fputs(message,run_log);fputc('\n',run_log);fflush(run_log); }
}
static LONG WINAPI crash_filter(EXCEPTION_POINTERS *e)
{
    FILE *f=fopen(log_path,"a");
    if(f) {
        const uintptr_t base=(uintptr_t)GetModuleHandleA(NULL);
        const IMAGE_NT_HEADERS *nt=(const IMAGE_NT_HEADERS *)(base+((const IMAGE_DOS_HEADER *)base)->e_lfanew);
        const uintptr_t end=base+nt->OptionalHeader.SizeOfImage;
        fprintf(f,"Crash: code 0x%08lX, exe base 0x%llX\n",(unsigned long)e->ExceptionRecord->ExceptionCode,(unsigned long long)base);
        fprintf(f,"  fault offset 0x%llX\n",(unsigned long long)((uintptr_t)e->ExceptionRecord->ExceptionAddress-base));
        if(e->ExceptionRecord->ExceptionCode==EXCEPTION_ACCESS_VIOLATION && e->ExceptionRecord->NumberParameters>=2)
            fprintf(f,"  access %s of address 0x%llX\n",e->ExceptionRecord->ExceptionInformation[0]==1 ? "write" : e->ExceptionRecord->ExceptionInformation[0]==8 ? "execute" : "read",
                (unsigned long long)e->ExceptionRecord->ExceptionInformation[1]);
        const uintptr_t *sp=(const uintptr_t *)e->ContextRecord->Rsp;
        unsigned hits=0;
        fprintf(f,"  code offsets found on the stack (newest first):\n");
        for(unsigned i=0;i<4096 && hits<40;++i) {
            if(IsBadReadPtr(sp+i,sizeof(*sp))) break;
            if(sp[i]>base && sp[i]<end) { fprintf(f,"    0x%llX\n",(unsigned long long)(sp[i]-base));++hits; }
        }
        fclose(f);
    }
    return EXCEPTION_EXECUTE_HANDLER;
}
void hmbtn_crash_log_install(void)
{
    char *pref=SDL_GetPrefPath("btnreborn","BackToNatureReborn");
    if(!pref) return;
    snprintf(log_path,sizeof(log_path),"%scrash.log",pref);
    /* Everything the game prints (including the error that closes it) goes to last-run.log. */
    char run_path[1024];
    snprintf(run_path,sizeof(run_path),"%slast-run.log",pref);
    /* Only when launched without a console (Start Menu/Desktop shortcut); tests and terminals keep their own output. */
    const HANDLE out_handle=GetStdHandle(STD_OUTPUT_HANDLE);
    const bool no_console=!out_handle || out_handle==INVALID_HANDLE_VALUE;
    run_log=no_console ? fopen(run_path,"w") : NULL;
    if(run_log) {
        setvbuf(run_log,NULL,_IONBF,0);
        SDL_SetLogOutputFunction(log_to_file,NULL);
        FILE *out=freopen(run_path,"a",stdout);FILE *err=freopen(run_path,"a",stderr);
        if(out) setvbuf(stdout,NULL,_IONBF,0);
        if(err) setvbuf(stderr,NULL,_IONBF,0);
    }
    SDL_free(pref);
    SetUnhandledExceptionFilter(crash_filter);
}
#else
void hmbtn_crash_log_install(void) {}
#endif
