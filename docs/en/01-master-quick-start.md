# First Master request over RTU

[Русский](../ru/01-master-quick-start.md)

Read 15 Holding Registers starting at address 999 on unit 1. The program simulates transmission and the
device reply, as in example 13. The exchange ends when the application obtains `MbMasterResult`. Use
Bash and GCC with C99 support. Work in the package root.

## Enable the role and transport

Create `app_master_config.h` in the current directory. This configuration needs two source modules for
the request: `src/mb_master.c` and `src/mb_crc.c`.

```c
#ifndef APP_MASTER_CONFIG_H
#define APP_MASTER_CONFIG_H
#include "yambex_master_config.h"
#define MB_FEATURE_MASTER
#define MB_FEATURE_MASTER_RTU
#endif
```

## Prepare the exchange

[![Master request, reply reception and result release](../uml/svg/master_rtu_sequence.en.svg)](../uml/svg/master_rtu_sequence.en.svg)

Save the following code in `first_master.c` next to the configuration file. The first command-line
argument selects an exception reply. Timestamps are in microseconds from the start of the example.

```c
#include "yambex_master.h"
#include <stdio.h>

int main(int argc, char **argv)
{
    MbMaster master;
    MbMasterEndpoint ep = {0};
    MbMasterRequest req = {3, 999, 15, NULL, 0};
    MbMasterResult result;
    MbMasterToken token;
    uint8_t tx[8], rx[35], reply[35] = {1, 3, 30};
    uint16_t size, crc, length = 33;
    unsigned i;
    (void)argv;

    if (mbMasterInit(&master, tx, sizeof(tx), rx, sizeof(rx)) != MB_MASTER_OK)
        return 1;
    ep.master = &master;
    ep.mode = MB_MODE_RTU;
    ep.unit = 1;
    ep.path = &ep;
    ep.response_timeout_us = 30000;
    ep.total_timeout_us = 50000;
    if (mbMasterStart(&master, &ep, &req, 0) != MB_MASTER_OK)
        return 1;

    const uint8_t *frame = mbMasterGetTx(&master, &size, &token);
    if (!frame || size != 8)
        return 1;
    printf("TX FC=%u, bytes=%u\n", (unsigned)frame[1], (unsigned)size);
    mbMasterOnTx(&master, token, size,
                 MB_MASTER_TX_SENT | MB_MASTER_TX_RELEASED, 0, 1000);

    if (argc > 1) {
        reply[1] = 0x83;
        reply[2] = 0x02;
        length = 3;
    } else {
        for (i = 0; i < 15; ++i)
            reply[4 + 2 * i] = (uint8_t)(i + 1);
    }
    crc = mbCalculateCrc(reply, length);
    reply[length++] = (uint8_t)crc;
    reply[length++] = (uint8_t)(crc >> 8);
    if (mbMasterOnRtuRx(&master, token, reply, length,
            MB_MASTER_RX_START | MB_MASTER_RX_END, 2000) != MB_MASTER_FRAME_RETAINED)
        return 1;

    mbMasterPoll(&master, 2000);
    if (!mbMasterTakeResult(&master, &result))
        return 1;
    int ok = 0;
    if (result.outcome == MB_MASTER_SUCCESS && result.pdu_size == 32) {
        ok = argc == 1;
        for (i = 0; i < 15; ++i) {
            unsigned value = ((unsigned)result.pdu[2 + 2 * i] << 8)
                             | result.pdu[3 + 2 * i];
            printf("%u%c", value, i == 14 ? '\n' : ' ');
            if (value != i + 1)
                ok = 0;
        }
    } else if (result.outcome == MB_MASTER_EXCEPTION) {
        printf("exception=%02X\n", (unsigned)result.exception);
        ok = argc > 1 && result.exception == 2;
    }
    return mbMasterReleaseResult(&master) == MB_MASTER_OK && ok ? 0 : 1;
}
```

## Build and check the result

```bash
gcc -std=c99 -Wall -Wextra -Isrc -I. -DYAMBEX_MASTER_CONFIG_HEADER=app_master_config.h \
  first_master.c src/mb_master.c src/mb_crc.c -o first_master
./first_master
./first_master exception
```

Both runs print `TX FC=3, bytes=8`. The next line of the first run lists the numbers 1 through 15. The
second run prints `exception=02` on that line. Each run returns 0 when the result matches the simulated
reply.

In firmware, pass the bytes from `mbMasterGetTx` to the driver. Report the operation token and actual
send time through `mbMasterOnTx`. Set `MB_MASTER_TX_RELEASED` when the driver has finished reading the
buffer. Pass the received bytes to `mbMasterOnRtuRx`. While the exchange is active, call `mbMasterPoll`
with the current time, even if no reply arrives. Process the values before `mbMasterReleaseResult`.

[One Master operation, cancellation and line recovery](../MASTER_GUIDE_EN.md) ·
[Complete example 13 with field publication](../../examples/13_master_fields/README.en.md)
