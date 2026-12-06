/*
 * command_parser.c - Minimal line buffer for incoming JSON-lines commands.
 *
 * Accepts newline-terminated lines over UART and dispatches them to the
 * greenhouse controller. Full JSON parsing (e.g. jsmn) will be plugged in
 * during Phase 2 when the ESP32 Ethernet board is connected.
 */
#include "command_parser.h"

#include <stddef.h>
#include <string.h>

#include "greenhouse_controller.h"
#include "logger.h"

static char   s_line_buf[160];
static size_t s_line_len = 0U;

static void handle_line(const char *line)
{
    if (strstr(line, "\"auto\"") != NULL) {
        bool ok = gh_controller_request_mode(GH_STATE_AUTO_CONTROL);
        gh_log_printf("{\"type\":\"ack\",\"target\":\"mode\",\"status\":\"%s\"}\n",
                      ok ? "accepted" : "rejected");
    } else if (strstr(line, "\"manual\"") != NULL) {
        bool ok = gh_controller_request_mode(GH_STATE_MANUAL_CONTROL);
        gh_log_printf("{\"type\":\"ack\",\"target\":\"mode\",\"status\":\"%s\"}\n",
                      ok ? "accepted" : "rejected");
    } else {
        gh_log_json("{\"type\":\"ack\",\"status\":\"rejected\",\"reason\":\"unknown_command\"}");
    }
}

void command_parser_feed_char(char c)
{
    if (c == '\r') {
        return;
    }
    if (c == '\n') {
        s_line_buf[s_line_len] = '\0';
        if (s_line_len > 0U) {
            handle_line(s_line_buf);
        }
        s_line_len = 0U;
        return;
    }
    if (s_line_len < (sizeof(s_line_buf) - 1U)) {
        s_line_buf[s_line_len++] = c;
    } else {
        /* Line overflow: discard until next newline. */
        s_line_len = 0U;
    }
}
