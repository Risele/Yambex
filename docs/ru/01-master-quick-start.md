# Первый запрос Master по RTU

[English](../en/01-master-quick-start.md)

Прочитайте 15 Holding Registers с адреса 999 у устройства 1. В этом опыте программа имитирует передачу и ответ устройства, как в примере 13. Обмен завершается получением `MbMasterResult`. Для запуска нужны Bash и компилятор GCC с поддержкой C99. Работайте в корне комплекта.

## Включите роль и транспорт

Создайте файл `app_master_config.h` в текущем каталоге. В этой конфигурации для запроса нужны два исходных модуля: `src/mb_master.c` и `src/mb_crc.c`.

```c
#ifndef APP_MASTER_CONFIG_H
#define APP_MASTER_CONFIG_H
#include "yambex_master_config.h"
#define MB_FEATURE_MASTER
#define MB_FEATURE_MASTER_RTU
#endif
```

## Подготовьте обмен

[![Запрос Master, приём ответа и освобождение результата](../uml/svg/master_rtu_sequence.svg)](../uml/svg/master_rtu_sequence.svg)

Сохраните следующий код в `first_master.c` рядом с файлом конфигурации. Первый аргумент командной строки включает ответ с исключением. Временные отметки приведены в микросекундах от начала опыта.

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

## Соберите и проверьте результат

```bash
gcc -std=c99 -Wall -Wextra -Isrc -I. -DYAMBEX_MASTER_CONFIG_HEADER=app_master_config.h \
  first_master.c src/mb_master.c src/mb_crc.c -o first_master
./first_master
./first_master exception
```

Оба запуска печатают `TX FC=3, bytes=8`. При первом запуске следующая строка содержит числа от 1 до 15. При втором она содержит `exception=02`. Оба запуска возвращают 0, когда результат совпадает с заданным ответом.

В изделии передайте байты из `mbMasterGetTx` драйверу. Сообщите номер операции и фактическое время отправки через `mbMasterOnTx`. Признак `MB_MASTER_TX_RELEASED` выставляют, когда драйвер закончил читать буфер. Передайте фактически принятые байты в `mbMasterOnRtuRx`. Пока обмен активен, вызывайте `mbMasterPoll` с текущим временем, в том числе при отсутствии ответа. Обработайте значения до `mbMasterReleaseResult`.

[Одна операция Master, отмена и восстановление линии](../MASTER_GUIDE_RU.md) · [Полный пример 13 с публикацией полей](../../examples/13_master_fields/README.md)
