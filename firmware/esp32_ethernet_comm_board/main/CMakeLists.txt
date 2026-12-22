idf_component_register(
    SRCS main.c bridge.c link.c mqtt.c network.c
    INCLUDE_DIRS "../../common" "../../third_party/jsmn"
)
