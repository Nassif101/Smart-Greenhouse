# Compiles the simulator from the same files as the STM32 and the ESP32.
FROM alpine:3.24 AS build
RUN apk add --no-cache gcc musl-dev
COPY firmware/common /firmware/common
COPY firmware/third_party/jsmn /firmware/third_party/jsmn
COPY firmware/stm32h7_main_controller /firmware/stm32h7_main_controller
COPY firmware/esp32_ethernet_comm_board/main /firmware/esp32_ethernet_comm_board/main
COPY software/simulator/greenhouse_sim.c /
RUN gcc -O2 -o /greenhouse_sim /greenhouse_sim.c \
    -I/firmware/common -I/firmware/third_party/jsmn \
    -I/firmware/stm32h7_main_controller/App -I/firmware/stm32h7_main_controller/Drivers \
    -I/firmware/esp32_ethernet_comm_board/main \
    /firmware/esp32_ethernet_comm_board/main/bridge.c \
    /firmware/stm32h7_main_controller/App/*.c -lm

# mosquitto_sub and mosquitto_pub come with the broker's image.
FROM eclipse-mosquitto:2.0.23
COPY --from=build /greenhouse_sim /
COPY software/simulator/run.sh /
CMD ["/run.sh"]
