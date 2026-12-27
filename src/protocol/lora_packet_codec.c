#include "lora_packet_codec.h"
#include "base64.h"
#include "parson.h"
#include "Util/json.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

size_t lora_packet_encode_downlink(const char *text, unsigned char *frame,
                                   size_t capacity, double *preamble)
{
    static const unsigned char prefix[] = {2, 0, 0, 3, '{', '"', 't', 'x', 'p', 'k', '"', ':'};
    if (!text) {
        return 0;
    }
    size_t n = strnlen(text, capacity);
    size_t length = sizeof(prefix) + n + 1;
    if (length >= capacity) {
        return 0;
    }

    JSON_Value *root = json_parse_string(text);
    JSON_Object *object = json_value_get_object(root);
    if (!object) {
        json_value_free(root);
        return 0;
    }
    *preamble = json_object_get_number(object, "prea");
    json_value_free(root);
    memcpy(frame, prefix, sizeof(prefix));
    memcpy(frame + sizeof(prefix), text, n);
    frame[length - 1] = '}';
    return length;
}

uint8_t lora_packet_message_type(const char *message)
{
    JSON_Value *root = message ? json_parse_string(message) : NULL;
    const char *data = json_object_get_string(json_value_get_object(root), "data");
    uint8_t type = WAVE_MESSAGE_INVALID;
    if (data) {
        uint8_t payload[256];
        size_t n = strlen(data);
        size_t body = strspn(data, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/");
        if (n <= 344 && (body == n || (n % 4 == 0 && n - body <= 2 &&
                                      strspn(data + body, "=") == n - body)) &&
            b64_to_bin(data, (int)n, payload, sizeof(payload)) >= 11 &&
            payload[0] == WAVE_MESSAGE_UNCONFIRMED && !(payload[10] & 0x20)) {
            type = WAVE_MESSAGE_UNCONFIRMED;
        }
    }
    json_value_free(root);
    return type;
}

bool lora_packet_is_valid(const char *packet)
{
    json_item_t *root = json_item_parse_from_text(packet);
    bool valid = root && root->type == JSON_OBJECT;
    json_item_destroy(root);
    return valid;
}

void lora_packet_decode_uplink(const char *text, bool online, uplink_receiver_t receive)
{
    json_item_t *root = json_item_parse_from_text(text);
    json_item_t *array = root ? json_item_get_subitem_by_name(root, "rxpk") : NULL;
    if (!array || array->type != JSON_ARRAY) {
        json_item_destroy(root);
        return;
    }

    for (json_item_t *received_packet = array->value; received_packet; received_packet = received_packet->next) {
        if (received_packet->type != JSON_OBJECT || !received_packet->value) {
            continue;
        }
        char *packet = malloc((size_t)json_item_eval_parse_text_len(received_packet) + 1);
        if (!packet) {
            fprintf(stderr, "Cannot allocate uplink payload\n");
            break;
        }
        json_item_parse_to_text(received_packet, packet);
        if (!receive(packet, online)) {
            break;
        }
    }
    json_item_destroy(root);
}

bool lora_packet_encode_upgrade(char *packet, size_t capacity, const uint8_t *payload,
                                uint8_t size, unsigned frequency_hz, int preamble)
{
    char data[345];
    if (bin_to_b64(payload, size, data, sizeof(data)) < 0) {
        return false;
    }
    int n = snprintf(packet, capacity,
        "{\"powe\":27,\"imme\":true,\"chan\":0,\"rfch\":0,\"freq\":%.6f,"
        "\"codr\":\"4/8\",\"datr\":\"SF10BW125\",\"prea\":%d,\"size\":%u,\"data\":\"%s\"}",
        frequency_hz / 1e6, preamble, size, data);
    return n >= 0 && (size_t)n < capacity;
}
