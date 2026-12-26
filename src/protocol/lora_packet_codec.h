#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

#define WAVE_MESSAGE_UNCONFIRM 0x40
#define WAVE_MESSAGE_INVALID   0x00
uint8_t lora_packet_message_type(const char *message);
size_t lora_packet_encode_downlink(const char *packet, unsigned char *frame,
                                   size_t capacity, double *preamble);
/* Receiver takes ownership of each serialized packet, even on rejection. */
typedef bool (*uplink_receiver_t)(char *packet, bool online);
void lora_packet_decode_uplink(const char *text, bool online, uplink_receiver_t receive);
bool lora_packet_is_valid(const char *packet);
