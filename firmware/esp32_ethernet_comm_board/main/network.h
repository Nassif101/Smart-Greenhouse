/*
 * network.h - Ethernet, an address from the router, and the time from the internet.
 */
#ifndef NETWORK_H
#define NETWORK_H

#include <stdint.h>

void network_start(void);

/* Seconds since midnight in the configured time zone, -1 until the time is known. */
int32_t network_local_s(void);

#endif /* NETWORK_H */
