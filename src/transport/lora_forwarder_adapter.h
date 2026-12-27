#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef bool (*node_reply_handler_t)(uint8_t *payload, uint16_t length);
void lora_forwarder_register(void (*receive)(void *), node_reply_handler_t reply);
bool lora_forwarder_receive_reply(uint8_t *payload, uint16_t length);
void lora_forwarder_receive_uplink(const char *text);
void lora_forwarder_get_counters(int *received_count, int *valid_count, int *transmitted_count, int *invalid_count, int *unchecked_count);
