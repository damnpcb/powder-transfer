/* Sama inicjalizacja: nic się nie rusza i WN jest wyłączone. */
#include "board.h"
#include "stepper.h"
#include "limits.h"
#include "analog.h"
#include "hv.h"

int main(void)
{
    board_init();
    analog_init();
    hv_init();
    stepper_init();
    limits_init();

    limit_attach(LIMIT_1, MOTOR_1, -1);   /* krańcówki przypisz do swojej mechaniki */
    limit_attach(LIMIT_2, MOTOR_1, +1);

    board_watchdog_start();

    uint32_t t = 0;
    for (;;) {
        board_watchdog_kick();
        if (millis() - t >= 500u) {
            static bool led;
            t = millis();
            board_led(led = !led);        /* miganie = program działa */
        }
        /* Tu Twoja sekwencja. Nie używaj długich delay_ms(): watchdog ma 500 ms. */
    }
}
