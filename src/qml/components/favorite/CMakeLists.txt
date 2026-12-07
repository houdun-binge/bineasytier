# 收藏节点页的行组件与编辑/导入对话框
# 列表元素为相对 src/qml/ 的路径，由根 CMake 统一设置别名。
set(_favorite_qml
    components/favorite/FavoriteNodeRow.qml
    components/favorite/FavoriteNodeEditDialog.qml
    components/favorite/FavoriteUrlImportDialog.qml
)
list(APPEND BINEASYTIER_QML_SHARED_FILES ${_favorite_qml})

set(BINEASYTIER_QML_SHARED_FILES ${BINEASYTIER_QML_SHARED_FILES} PARENT_SCOPE)
