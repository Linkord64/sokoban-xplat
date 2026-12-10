/* Интерфейс платформенного слоя: 6 функций, специфичных для каждой ОС. */
#ifndef PLATFORM_H
#define PLATFORM_H

#include <stdint.h>
#include "engine.h"

/* Подготовить экран и ввод (0 — успех). */
int plat_init(void);

/* Восстановить состояние терминала/экрана перед выходом. */
void plat_quit(void);

/* Неблокирующее чтение клавиши (KEY_NONE, если очередь ОС пуста). */
int plat_key(void);

/* Монотонное время в миллисекундах. */
uint32_t plat_ticks(void);

/* Короткая пауза в миллисекундах (в Web не используется). */
void plat_sleep(int ms);

/* Отобразить экранный буфер 80x25 на реальном экране. */
void plat_present(const Screen *s);

#endif
