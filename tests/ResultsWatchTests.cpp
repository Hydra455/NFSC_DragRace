#include <cassert>
#include <cstdint>
#include <cwchar>
#include <string>
#define CALLBACK
using LONG=std::int32_t;
using DWORD=std::uint32_t;
using PVOID=void*;
using HMODULE=void*;
using LPCWSTR=const wchar_t*;
constexpr DWORD EXCEPTION_ACCESS_VIOLATION=0xC0000005,EXCEPTION_ILLEGAL_INSTRUCTION=0xC000001D;
constexpr DWORD EXCEPTION_INT_DIVIDE_BY_ZERO=0xC0000094,EXCEPTION_IN_PAGE_ERROR=0xC0000006;
constexpr LONG EXCEPTION_CONTINUE_SEARCH=0;
constexpr DWORD GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS=4,GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT=2;
constexpr unsigned MAX_PATH=260,MB_OK=0,MB_ICONERROR=0x10,MB_TASKMODAL=0x2000,MB_SETFOREGROUND=0x10000;
struct EXCEPTION_RECORD { DWORD ExceptionCode{};void* ExceptionAddress{};DWORD NumberParameters{};std::uintptr_t ExceptionInformation[15]{}; };
struct CONTEXT { DWORD Eax{},Ecx{},Edx{}; };
struct EXCEPTION_POINTERS { EXCEPTION_RECORD* ExceptionRecord{};CONTEXT* ContextRecord{}; };
LONG InterlockedExchange(volatile LONG* object,LONG value) { auto previous=*object;*object=value;return previous; }
LONG InterlockedCompareExchange(volatile LONG* object,LONG value,LONG comparison) { auto previous=*object;if (previous==comparison) *object=value;return previous; }
DWORD tick=100,threadId=2;
DWORD GetTickCount() { return tick; }
DWORD GetCurrentThreadId() { return threadId; }
unsigned handlerAdds{},messages{};
std::wstring lastMessage;
PVOID AddVectoredExceptionHandler(unsigned first,LONG(*callback)(EXCEPTION_POINTERS*)) { assert(!first && callback);++handlerAdds;return reinterpret_cast<PVOID>(1); }
bool GetModuleHandleExW(DWORD flags,LPCWSTR address,HMODULE* module) {
    assert(flags==6 && reinterpret_cast<std::uintptr_t>(address)==0x401234);
    *module=reinterpret_cast<HMODULE>(0x400000);return true;
}
DWORD GetModuleFileNameW(HMODULE module,wchar_t* path,unsigned length) {
    assert(module==reinterpret_cast<HMODULE>(0x400000) && length==MAX_PATH);
    std::wcscpy(path,L"C:\\Games\\speed.exe");return 18;
}
int MessageBoxW(void*,const wchar_t* message,const wchar_t*,unsigned) { ++messages;lastMessage=message;return 0; }
#include "../src/ResultsWatch.h"
int main() {
    EXCEPTION_RECORD record;record.ExceptionCode=EXCEPTION_ACCESS_VIOLATION;
    record.ExceptionAddress=reinterpret_cast<void*>(0x401234);
    record.NumberParameters=2;record.ExceptionInformation[1]=0xDEADBEEF;
    CONTEXT context{1,2,3};EXCEPTION_POINTERS pointers{&record,&context};
    assert(result_watch::Exception(&pointers)==EXCEPTION_CONTINUE_SEARCH && !messages);
    result_watch::Arm();assert(handlerAdds==1);
    record.ExceptionCode=0xE06D7363;
    assert(result_watch::Exception(&pointers)==EXCEPTION_CONTINUE_SEARCH && !messages);
    record.ExceptionCode=EXCEPTION_ACCESS_VIOLATION;
    threadId=3;result_watch::Exception(&pointers);assert(!messages);
    threadId=2;tick+=10001;result_watch::Exception(&pointers);assert(!messages);
    result_watch::Arm();assert(handlerAdds==1);
    result_watch::Mark(result_watch::Phase::Results);
    assert(result_watch::Exception(&pointers)==EXCEPTION_CONTINUE_SEARCH && messages==1);
    assert(lastMessage.find(L"Phase: native results")!=std::wstring::npos);
    assert(lastMessage.find(L"Module: speed.exe")!=std::wstring::npos);
    assert(lastMessage.find(L"Offset: 00001234")!=std::wstring::npos);
    assert(lastMessage.find(L"Code: C0000005")!=std::wstring::npos);
    assert(lastMessage.find(L"DEADBEEF")!=std::wstring::npos);
    result_watch::Exception(&pointers);assert(messages==1);
    result_watch::Arm();result_watch::Disarm();result_watch::Exception(&pointers);assert(messages==1);
    result_watch::Arm();result_watch::Exception(nullptr);assert(messages==1);
    result_watch::Exception(&pointers);assert(messages==2);
}
