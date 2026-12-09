/**
 * @file WinTaskDialogApi.h
 * @brief TaskDialogIndirect 的动态解析（头文件内联，仅 Windows 可用）
 *
 * 为什么不用直接调用：模板库（libcomctl32.a）里 TaskDialogIndirect 属于
 * comctl32 v6 的导出集。若目标进程没有 comctl32 v6 激活上下文（例如测试
 * 可执行文件没有清单），加载期就会以 0xc0000139（entry point not found）
 * 直接失败，连 main 都进不去。改为运行时 GetProcAddress：
 * - 清单生效时正常拿到 v6 实现；
 * - 未生效时返回空指针，调用方回落 MessageBoxW，功能不丢。
 */
#pragma once

#ifndef _WIN32
#error "WinTaskDialogApi.h 仅用于 Windows 编译单元"
#endif

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include <windows.h>
#include <commctrl.h>

namespace bineasytier::platform::win32 {

/// TaskDialogIndirect 的函数指针签名
using TaskDialogIndirectFn = HRESULT(WINAPI *)(const TASKDIALOGCONFIG *, int *, int *, BOOL *);

/// 解析 TaskDialogIndirect；不可用时返回 nullptr（结果缓存，不重复查找）
inline TaskDialogIndirectFn taskDialogIndirectFn()
{
    static TaskDialogIndirectFn fn = []() -> TaskDialogIndirectFn {
        HMODULE module = LoadLibraryW(L"comctl32.dll");
        if (!module)
            return nullptr;
        // 显式取 v6 上下文里的实现：先确保 Common-Controls 已初始化
        INITCOMMONCONTROLSEX icc = {};
        icc.dwSize = sizeof(INITCOMMONCONTROLSEX);
        icc.dwICC = ICC_STANDARD_CLASSES;
        if (auto init = reinterpret_cast<BOOL(WINAPI *)(LPINITCOMMONCONTROLSEX)>(
                GetProcAddress(module, "InitCommonControlsEx")))
            init(&icc);

        return reinterpret_cast<TaskDialogIndirectFn>(
            GetProcAddress(module, "TaskDialogIndirect"));
    }();
    return fn;
}

/// TaskDialog 是否可用
inline bool taskDialogAvailable()
{
    return taskDialogIndirectFn() != nullptr;
}

/// 调用 TaskDialogIndirect；不可用时返回 E_NOTIMPL
inline HRESULT showTaskDialog(const TASKDIALOGCONFIG *config, int *button, int *radio,
                              BOOL *verification)
{
    const TaskDialogIndirectFn fn = taskDialogIndirectFn();
    if (!fn)
        return E_NOTIMPL;
    return fn(config, button, radio, verification);
}

} // namespace bineasytier::platform::win32
