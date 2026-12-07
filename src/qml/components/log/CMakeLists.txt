# 日志页的行组件
# 列表元素为相对 src/qml/ 的路径，由根 CMake 统一设置别名。
set(_log_qml
    components/log/LogEntryRow.qml
)
list(APPEND BINEASYTIER_QML_SHARED_FILES ${_log_qml})

set(BINEASYTIER_QML_SHARED_FILES ${BINEASYTIER_QML_SHARED_FILES} PARENT_SCOPE)
