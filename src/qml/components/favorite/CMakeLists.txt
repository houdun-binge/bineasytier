# 收藏节点页的行组件
# 列表元素为相对 src/qml/ 的路径，由根 CMake 统一设置别名。
set(_favorite_qml
    components/favorite/FavoriteNodeRow.qml
)
list(APPEND BINET_QML_SHARED_FILES ${_favorite_qml})

set(BINET_QML_SHARED_FILES ${BINET_QML_SHARED_FILES} PARENT_SCOPE)
