add_bineasytier_library(bineasytier_config
    NetworkConf.cpp
    NetworkConfToml.cpp
    ConfigValidator.cpp
    ConfigUrlCodec.cpp
    ConfigUrlCodec.h
    ConfigPayloadBuilder.cpp
    ConfigPayloadBuilder.h
    X25519KeyHelper.cpp
    X25519KeyHelper.h
)
target_link_libraries(bineasytier_config PUBLIC Qt6::Core bineasytier_log OpenSSL::Crypto)
