#ifndef LAB_CHANNEL_H
#define LAB_CHANNEL_H
#include "ipc.h"

enum { OK, INVALID, ZERO, IO_ERROR, STOP };
typedef struct {
    int owner, length, status;
    char data[4096];
} Packet;

static Mapping memory;
static Gate request, reply;
static Packet *packet;

static int connect_channel(int id, int create)
{
    object_name(memory.name, "os3_memory_", id, 0);
    object_name(request.name, "os3_request_", id, 0);
    object_name(reply.name, "os3_reply_", id, 0);
    if (!map_open(&memory, sizeof(Packet), create) ||
        !gate_open(&request, create, 0) || !gate_open(&reply, create, 0))
        return 0;
    packet = memory.view;
    if (create) packet->owner = process_id();
    return 1;
}

static int disconnect(int status)
{
    int bad = gate_close(&request);
    bad |= gate_close(&reply);
    bad |= map_close(&memory);
    if (bad) return failure("Не удалось освободить объекты обмена");
    return status;
}
#endif
