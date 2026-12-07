# 临时凭证对话框的三个视图：列表 / 表单 / 结果。
# 与 config_form 同理，列表元素为相对 src/qml/ 的路径，由根 CMake 统一设置别名。
set(_credential_qml
    components/credential/CredentialRow.qml
    components/credential/CredentialListView.qml
    components/credential/CredentialFormView.qml
    components/credential/CredentialOutcomeView.qml
)
list(APPEND BINEASYTIER_QML_SHARED_FILES ${_credential_qml})

set(BINEASYTIER_QML_SHARED_FILES ${BINEASYTIER_QML_SHARED_FILES} PARENT_SCOPE)
