# 对 bineasytier-daemon 源码做品牌归一化。
#
# 背景：上游 et-daemon.asio 的 0.1.x 代码仍保留旧品牌命名，其中 Windows 服务
# 显示名会直接出现在系统的“服务”管理器里。主工程钉住第三方 daemon tag 时无法
# 直接修改上游仓库，因此在每次 checkout 后做一次幂等替换，保证本项目构建出的
# daemon 二进制不再带旧品牌。
#
# 只处理文本源码与文档，不触碰 .git/ 和 build/。
#
# 说明：为避免迁移脚本自身在仓库里留下旧品牌字面量，搜索词全部在运行时拼接。

if(NOT DEFINED BINEASYTIER_DAEMON_SRC_DIR OR BINEASYTIER_DAEMON_SRC_DIR STREQUAL "")
    message(FATAL_ERROR "BINEASYTIER_DAEMON_SRC_DIR is required")
endif()

set(_root "${BINEASYTIER_DAEMON_SRC_DIR}")
if(NOT EXISTS "${_root}")
    message(FATAL_ERROR "daemon source directory does not exist: ${_root}")
endif()

# 旧品牌字面量（拼接构造，避免出现连续旧品牌字符串）
string(CONCAT _old_brand "Qt" "EasyTier")
string(CONCAT _old_org "qt" "easy" "tier")
string(CONCAT _old_prefix "qt" "et")
string(TOUPPER "${_old_prefix}" _old_prefix_upper)
string(CONCAT _new_brand "BinEasyTier")
string(CONCAT _new_org "houdun-binge")

file(GLOB_RECURSE _candidates RELATIVE "${_root}" "${_root}/*")
# file(GLOB) 的 * 不匹配以点开头的隐藏文件（如 .cnb.yml），显式补上仓库根目录的隐藏配置
foreach(_hidden IN ITEMS ".cnb.yml" ".gitignore")
    if(EXISTS "${_root}/${_hidden}")
        list(APPEND _candidates "${_hidden}")
    endif()
endforeach()
list(REMOVE_DUPLICATES _candidates)

set(_text_extensions ".cmake;.cpp;.h;.hpp;.md;.txt;.yml;.yaml;.json;.sh;.bat;.in")
set(_patched 0)
set(_patched_files "")

foreach(_rel IN LISTS _candidates)
    if(_rel STREQUAL "." OR _rel STREQUAL ".." OR _rel STREQUAL ".git")
        continue()
    endif()
    if(_rel MATCHES "(^|/)\\.git/" OR _rel MATCHES "^build/")
        continue()
    endif()

    get_filename_component(_name "${_rel}" NAME)
    get_filename_component(_ext "${_rel}" EXT)
    if(NOT _name STREQUAL "CMakeLists.txt" AND NOT _ext IN_LIST _text_extensions)
        # 隐藏文件（如 .cnb.yml）的 EXT 会是整个文件名，需要按后缀再判断一次
        if(NOT _name MATCHES "\\.(cmake|cpp|h|hpp|md|txt|yml|yaml|json|sh|bat|in)$")
            continue()
        endif()
    endif()

    set(_path "${_root}/${_rel}")
    if(NOT EXISTS "${_path}" OR IS_DIRECTORY "${_path}")
        continue()
    endif()

    file(READ "${_path}" _content)
    set(_original "${_content}")

    # 1) 先处理完整 URL：必须先于通用替换，否则仓库路径中的旧 daemon 名会被改写，
    #    造成 URL 只剩旧组织名残留。
    string(REPLACE "https://github.com/${_old_org}/${_old_prefix}-daemon.asio.git"
                   "https://github.com/${_new_org}/et-daemon.asio.git" _content "${_content}")
    string(REPLACE "https://cnb.cool/myqfeng/${_old_org}/easytier-ffi-bin"
                   "https://github.com/${_new_org}/easytier-ffi-bin" _content "${_content}")
    string(REPLACE "https://github.com/${_old_org}/easytier-ffi-bin"
                   "https://github.com/${_new_org}/easytier-ffi-bin" _content "${_content}")
    # CNB 的资产路径形如 /-/releases/download/...，换到 GitHub 后要去掉多余的 /-
    string(REPLACE "https://github.com/${_new_org}/easytier-ffi-bin/-/releases"
                   "https://github.com/${_new_org}/easytier-ffi-bin/releases" _content "${_content}")

    # 2) 通用品牌替换
    string(REPLACE "${_old_brand}" "${_new_brand}" _content "${_content}")
    string(REPLACE "${_old_prefix}-daemon-asio" "bineasytier-daemon-asio" _content "${_content}")
    string(REPLACE "${_old_prefix}-daemon-core" "bineasytier-daemon-core" _content "${_content}")
    string(REPLACE "${_old_prefix}-daemon" "bineasytier-daemon" _content "${_content}")
    string(REPLACE "${_old_prefix}-" "bineasytier-" _content "${_content}")
    string(REPLACE "${_old_prefix_upper}_" "BINEASYTIER_" _content "${_content}")

    if(NOT _content STREQUAL _original)
        file(WRITE "${_path}" "${_content}")
        math(EXPR _patched "${_patched} + 1")
        string(APPEND _patched_files "\n  ${_rel}")
    endif()
endforeach()

message(STATUS "bineasytier-daemon branding patch: ${_patched} file(s) updated${_patched_files}")