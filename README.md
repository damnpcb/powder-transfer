# Sterownik NUCLEO-F401RE: 3 silniki, płyta WN, ADC, 2 krańcówki

Same biblioteki, bez sekwencji. Po wgraniu nic się nie rusza, WN jest wyłączone, miga LD2.
Kod w C na rejestrach (CMSIS), bez HAL i Arduino. Ustawienia: `lib/sterownik/src/app_config.h`.

## Kompilacja
- **PlatformIO (VS Code):** otwórz folder, *Build*, *Upload*.
- **Makefile:** `make`, potem `make flash` albo skopiuj `build/firmware.bin` (lub gotowy `firmware.bin`) na dysk NUCLEO.

## Debugowanie (VS Code + Cortex-Debug)
Wymaga sterownika ST-Link (STSW-LINK009) oraz GCC i OpenOCD xPack w `%LOCALAPPDATA%\xPacks`
(ścieżki: `.vscode/launch.json`, `.vscode/tasks.json`). Podłącz NUCLEO przez USB i naciśnij F5.

- **Każde zatrzymanie CPU wyłącza WN** (`debug/openocd.cfg`). Po wznowieniu `hv_fault()` zwraca
  `HV_FAULT_STOP`; skasuj błąd przez `hv_clear_fault()` i ponownie wywołaj `hv_enable(true)`.
- Silniki i watchdog stoją razem z CPU.
- Wyłączenie WN wykonuje komputer przez USB, z opóźnieniem. To nie jest zabezpieczenie:
  krokowo debuguj przy odłączonym zasilaniu płyty WN.

## Podłączenie

| Funkcja | Pin STM32 | Złącze Nucleo |
|---|---|---|
| STEP1 / DIR1 | PB10 / PA7 | D6 / D11 |
| STEP2 / DIR2 | PA6 / PB5 | D12 / D4 |
| STEP3 / DIR3 | PB6 / PC7 | D10 / D9 |
| EN (wspólny, aktywny niski) | PB4 | D5 |
| Krańcówka 1 / 2 (NC do GND) | PB8 / PB9 | D15 / D14 |
| CHARGE → CN1-9 | PA8 | D7 |
| TR(−) → CN1-7 | PA9 | D8 |
| TR(+) → CN1-6 | PA10 | D2 |
| SR/DEV → CN1-14 | PA11 | CN10-14 |
| załączenie VB → CN1-10 | PB1 | CN10-24 |
| GRID ← CN1-8 | PA0 | A0 |
| SR ← CN1-13 | PA1 | A1 |
| prąd TR ← CN1-11 | PA4 | A2 |
| napięcie TR(−) ← CN1-12 | PB0 | A3 |
| ograniczenie CHARGE ← CN1-5 | PC1 | A4 |
| wolne wejście 0–3,3 V | PC0 | A5 |
| STOP sprzętowy (opcja, `HV_USE_BREAK`) | PB12 | CN10-16 |

Złącza CN1 **płyty WN** nie myl z CN1 na Nucleo. Masa wspólna: CN1-2 i CN1-3 płyty WN do GND.

### Elementy, które trzeba dodać
- Wyjścia do płyty WN: 1 kΩ szeregowo i 10 kΩ do GND po stronie STM32 (stan niski podczas resetu).
- Wejścia ADC (A0–A4): 10 kΩ szeregowo, a przy pinie STM32 10 nF do GND i BAT54S do GND/3,3 V.
- EN: 10 kΩ do zasilania logiki sterowników (silniki wyłączone podczas resetu).
- Długie przewody krańcówek: 1 kΩ szeregowo i 100 nF do GND przy pinie.

## Silniki: BTT TMC2208 v3.0 + 17HS4023
| TMC2208 | Podłącz do |
|---|---|
| VM, GND (zasilanie) | 12–24 V, kondensator min. 100 uF / 35 V tuż przy module |
| VIO, GND (logika) | 3,3 V i GND z Nucleo |
| EN, STEP, DIR | piny z tabeli wyżej |
| MS1, MS2 | GND = 1/8 kroku; oba do 3,3 V = 1/16 (zmień `MICROSTEPS`) |
| PDN/UART, pozostałe | nie podłączać |
| 1A/1B (M1) | jedno uzwojenie silnika |
| 2A/2B (M2) | drugie uzwojenie silnika |

- Pary uzwojeń znajdź omomierzem: ok. 3,5 Ohm w parze, przerwa między parami.
- Prąd: I_RMS = 0,657 * Vref (dla Rsense 0,11 Ohm). Start: Vref 0,9 V = ok. 0,6 A RMS.
- Nigdy nie odłączaj silnika przy włączonym zasilaniu.
- Po `stepper_enable(true)` odczekaj co najmniej 150 ms przed ruchem (strojenie StealthChop).
- 1/8 kroku: 1600 kroków/obr. `stepper_set_rpm()`, `stepper_move_rev()` liczą to same.

## Przed pierwszym włączeniem WN
1. Opis CN1 pochodzi ze zdjęć płytki. Sprawdź piny omomierzem.
2. **Napięcie V4 (CN1-4) nie jest znane.** R102 = 1 kΩ przy 24 V i pełnym wysterowaniu
   wydzielałby ponad 0,5 W, za dużo jak na tak mały rezystor, więc V4 jest raczej niższe (np. 5 V).
   Zmierz je w drukarce albo zacznij od 5 V z ograniczeniem prądu 50–100 mA.
3. CN1-21 (przypuszczalnie +24 V) zasil z ograniczeniem prądu, zacznij od 100–200 mA.
4. Limity wypełnienia ustawiono na 30%. Podnoś je dopiero po pomiarach sondą WN.
5. **SR działa odwrotnie:** 0% PWM to najwyższe napięcie SR/DEV, gdy pracuje CHARGE.
6. Nie używaj WN przy pyle tonera w powietrzu.

## Użycie

```c
stepper_enable(true);
delay_ms(150);
stepper_set_rpm(MOTOR_1, 60);            // albo stepper_set_speed() w krokach/s
stepper_set_accel(MOTOR_1, 3000);        // kroki/s^2
stepper_move_rev(MOTOR_1, 2.0f);         // 2 obroty, nie blokuje
if (!stepper_busy(MOTOR_1)) { }          // koniec ruchu
stepper_run(MOTOR_2, +1);                // obrót ciągły
stepper_stop(MOTOR_2);                   // hamowanie

limit_attach(LIMIT_1, MOTOR_1, -1);      // zatrzymuje ruch w kierunku -

float siatka = analog_value(AN_GRID);    // V
float prad   = analog_value(AN_TR_CURRENT); // uA
analog_calibrate(AN_SR, skala, offset);  // po pomiarze sondą WN

if (hv_enable(true)) {
    hv_set_charge(0.10f);                // 10%
    hv_set_transfer(-0.05f);             // TR(-) 5%; > 0 to TR(+)
}
hv_enable(false);                        // natychmiast wszystko wyłącza
```

`hv_set_*` działa dopiero po `hv_enable(true)`. Funkcje ruchu zwracają `false`, gdy silnik już
jedzie, EN jest wyłączone albo krańcówka blokuje kierunek.

## Zabezpieczenia WN
Wyłączenie następuje, gdy: siatka > 800 V przez 20 ms, ADC przestanie działać, procesor zgłosi
błąd albo watchdog nie dostanie sygnału przez ok. 0,5 s. Błąd: `hv_fault()`, kasowanie: `hv_clear_fault()`.
Przerwany przewód GRID wygląda jak brak napięcia, więc **to nie zastępuje wyłącznika zasilania**.

## Skale pomiarów
- GRID: 263,2 V/V (z rezystorów), zakres do ok. 868 V.
- Prąd TR: 14,7 µA/V (R472 = 68 kΩ), tylko jeden kierunek prądu.
- SR i TR(−): surowe napięcie na pinie, wymagają kalibracji.
- CH_LIMIT: ok. 0,6–0,7 V oznacza zadziałanie ograniczenia prądu.

## Testy na PC
`g++ -O2 -fpermissive -w -Itest -Ilib/sterownik/src test/test.cpp -o t && ./t`
