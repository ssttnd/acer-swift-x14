#include <windows.h>
#include <stdio.h>
// lt <dll> <stub> <out.bmp>|list : runs the sign-in module's own window and shows the status page
static LONG WINAPI Ex(EXCEPTION_POINTERS*e){auto a=e->ExceptionRecord->ExceptionAddress;HMODULE m=0;GetModuleHandleExW(6,(LPCWSTR)a,&m);wchar_t n[300]=L"?";GetModuleFileNameW(m,n,300);wprintf(L"crash %lx in %ls+%llx\n",e->ExceptionRecord->ExceptionCode,n,(ULONG64)a-(ULONG64)m);ExitProcess(9);}
static HMODULE m;static DWORD WINAPI Ui(void*){CoInitialize(0);((void(*)())GetProcAddress(m,"InitUI"))();puts("ui ended");return 0;}
static DWORD WINAPI Stop(void*){Sleep(8000);ExitProcess(3);}
static BOOL CALLBACK W(HWND h,LPARAM){DWORD p;GetWindowThreadProcessId(h,&p);if(p==GetCurrentProcessId()){wchar_t c[99];GetClassNameW(h,c,99);RECT r;GetWindowRect(h,&r);wprintf(L"window %ls %ld,%ld,%ld,%ld vis %d\n",c,r.left,r.top,r.right,r.bottom,IsWindowVisible(h));}return 1;}
int wmain(int c,wchar_t**a){setvbuf(stdout,0,_IONBF,0);SetErrorMode(0x8007);SetProcessDPIAware();SetUnhandledExceptionFilter(Ex);LoadLibraryW(a[2]);m=LoadLibraryW(a[1]);printf("load %p\n",m);if(!m)return 1;
 if(!wcscmp(a[3],L"list")){auto b=(BYTE*)m;auto n=(IMAGE_NT_HEADERS*)(b+((IMAGE_DOS_HEADER*)b)->e_lfanew);auto e=(IMAGE_EXPORT_DIRECTORY*)(b+n->OptionalHeader.DataDirectory[0].VirtualAddress);auto q=(DWORD*)(b+e->AddressOfNames);for(DWORD i=0;i<e->NumberOfNames;i++)printf("%s ",b+q[i]);return 0;}
 CreateThread(0,0,Stop,0,0,0);CreateThread(0,0,Ui,0,0,0);Sleep(1500);EnumWindows(W,0);
 for(int i=4;i<c;i++){char n[99];wcstombs(n,a[i],99);auto f=GetProcAddress(m,n);printf("call %s %p\n",n,f);if(f)((void(*)(PCWSTR))f)(L"Logging off...");Sleep(700);}
 HDC s=GetDC(0),d=CreateCompatibleDC(s);int N=8,Q=700,H=260;BITMAPINFO bi{{sizeof(BITMAPINFOHEADER),Q*2,H*4,1,32}};void*bits;HBITMAP b=CreateDIBSection(s,&bi,0,&bits,0,0);SelectObject(d,b);
 for(int k=0;k<N;k++){BitBlt(d,(k%2)*Q,(k/2)*H,Q,H,s,1090,770,SRCCOPY);Sleep(90);}
 BITMAPFILEHEADER bf{};bf.bfType=0x4D42;bf.bfOffBits=54;bf.bfSize=54+Q*2*H*4*4;FILE*f=_wfopen(a[3],L"wb");fwrite(&bf,14,1,f);fwrite(&bi,40,1,f);fwrite(bits,4,Q*2*H*4,f);fclose(f);puts("ok");ExitProcess(0);}
