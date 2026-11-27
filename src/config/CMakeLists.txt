add_binet_library(binet_config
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
target_link_libraries(binet_config PUBLIC Qt6::Core binet_log OpenSSL::Crypto)
