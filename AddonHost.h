// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <windows.h>
#include <bit>
#include <cstdint>
#include <filesystem>
#include <memory>
#include "Version.h"

namespace {
using Register=bool(*)(void*,uint32_t);
using Unregister=void(*)(void*);
constexpr uint32_t apiVersion=21;
HANDLE stopRequested{};

using Run=int(*)(HANDLE,const std::filesystem::path&,HANDLE,HINSTANCE);

struct Worker {
    Run run{};
    HMODULE module{};
    HANDLE instance{},stop{};
    std::filesystem::path dir;

    ~Worker() {
        if (stop) CloseHandle(stop);
        if (instance) CloseHandle(instance);
    }
};

DWORD WINAPI work(void* context) {
    auto* worker=static_cast<Worker*>(context);
    HMODULE module=worker->module;
    SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    int result=worker->run(GetCurrentProcess(),worker->dir,worker->stop,module);
    delete worker;
    FreeLibraryAndExitThread(module,result);
}

bool start(HMODULE module,const wchar_t* lockName,Run run,const char* plugin) {
    wchar_t file[MAX_PATH];
    DWORD size=GetModuleFileNameW(nullptr,file,MAX_PATH);
    if (!size || size>=MAX_PATH || !adanos::checkEngine(file,plugin)) return false;
    auto worker=std::make_unique<Worker>();
    worker->run=run;
    worker->dir=std::filesystem::path(file).parent_path();
    worker->instance=CreateMutexW(nullptr,FALSE,lockName);
    if (!worker->instance || GetLastError()==ERROR_ALREADY_EXISTS) return false;
    worker->stop=CreateEventW(nullptr,TRUE,FALSE,nullptr);
    if (!worker->stop) return false;
    // Keep our code resident until the HUD has released its resources. Never block
    // the render thread waiting for the UI thread to process a Windows message.
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                            reinterpret_cast<LPCWSTR>(module),&worker->module)) return false;
    HANDLE signal{};
    if (DuplicateHandle(GetCurrentProcess(),worker->stop,GetCurrentProcess(),&signal,
                        EVENT_MODIFY_STATE,FALSE,0)) {
        Worker* context=worker.release();
        HANDLE thread=CreateThread(nullptr,0,work,context,0,nullptr);
        if (thread) {
            CloseHandle(thread);
            stopRequested=signal;
            return true;
        }
        delete context;
        CloseHandle(signal);
    }
    FreeLibrary(module);
    return false;
}

bool registerWorker(HMODULE module,HMODULE host,const wchar_t* name,Run run,const char* plugin) {
    if (!module || !host || stopRequested) return false;
    auto add=std::bit_cast<Register>(GetProcAddress(host,"ReShadeRegisterAddon"));
    auto remove=std::bit_cast<Unregister>(GetProcAddress(host,"ReShadeUnregisterAddon"));
    if (!add || !remove || !add(module,apiVersion)) return false;
    try {
        if (start(module,name,run,plugin)) return true;
    } catch (...) {
        // Never propagate C++ exceptions into the host.
    }
    remove(module);
    return false;
}

void unregisterWorker(HMODULE module,HMODULE host) {
    if (!stopRequested) return;
    SetEvent(stopRequested);
    CloseHandle(stopRequested);
    stopRequested=nullptr;
    auto remove=std::bit_cast<Unregister>(GetProcAddress(host,"ReShadeUnregisterAddon"));
    if (remove) remove(module);
}
}
