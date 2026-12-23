# Knitting Counter v0.9.8

This build is based directly on the last known working project and adds only the requested changes.

## Pinout
GPIO0 battery ADC (divider 2x100k)
GPIO2 UP
GPIO1 DOWN
GPIO3 BACK
GPIO4 OK
GPIO7 Hall
GPIO6 buzzer
GPIO8 OLED SDA
GPIO9 OLED SCL

## Changes in v0.9.8
- Main counter and slot value editors show 4 digits immediately.
- Target editor shows 5 digits.
- Numeric editor: short OK/BACK only move cursor; long OK saves; long BACK cancels; timeout cancels.
- Long BACK (hold) anywhere in the menu or an editor immediately exits to the main screen, regardless of depth (current edit is cancelled).
- Up/down hold repeats after a short delay, then once per second.
- Timer editor is fixed `00:00`; short OK/BACK move selection, long OK saves, long BACK cancels.
- Timer becomes disabled automatically at 00:00. The stored preset remains and enabling again starts from the preset.
- Timer-finished sound has higher priority and cannot be cut by Hall/sensor sounds.
- Toggle screens use `Включено` / `Выключено`.
- Target has third action `Из слота` / `From slot`.
- Successful saved actions show a check mark and may play a save sound.
- Sound settings include Master sound, Save sound, Sensor sound and Click volume.
- Click volume previews the sound on every adjustment.
- Alert step is in the root menu, independent of the normal sound submenu; when enabled, `Шаг <n>` / `Step <n>` is shown in the lower-left of the main screen.
- Progress bar is narrower and leaves space for the battery icon.
- Battery monitoring is enabled; the divider (2x100k) is connected to GPIO0 (ADC1_CH0, works even with Wi-Fi on).
- Settings include an «О программе» / About screen.
- Numeric sliders save on a short OK press, matching the on-screen hint.
- «Система → Обновления» переработано: короткие строки, «Автообновления» открывается тумблером, «Периодичность» — прокручиваемым списком. Автообновление больше не держит Wi-Fi постоянно (поднимает его только на проверку и гасит), ручная проверка работает при выключенном Wi-Fi.
- Добавлен пункт «Принудительное обновление» — скачивает и устанавливает прошивку по URL обновления, не сравнивая версии (обходит проверку `version.txt`). Работает и при выключенном Wi-Fi (радио поднимается на время обновления).
- «Режим сна» перенесён из «Экран» в «Настройки устройства → Питание → Спящий режим»: «Питание» теперь содержит два пункта — **Keep-alive** (тумблер, периодичность, длительность, мощность) и **Спящий режим** (Автовыключение + зарезервированный второй пункт).
- **Автовыключение** (5…60 мин с шагом 5, по умолчанию 30 мин; можно выбрать «Выкл»): при бездействии экран гаснет, keep-alive останавливается, Wi-Fi/сайт/OTA выключаются — плата питания сама отключает устройство. Любая кнопка или датчик Холла будят устройство и возвращают keep-alive и Wi-Fi по настройкам.
- В корневом меню «Сигнал через шаги» перенесён на третье место (после «Временного таймера»), остальные пункты сдвинуты вниз.
- Долгое удержание **НАЗАД** в любом меню или редакторе сразу выходит на главный экран (текущее редактирование отменяется).
- Миграция настроек: старые значения «Режим сна» (5/10/20 мин) больше не превращаются в новое «Автовыключение» — при обновлении ставится 30 мин (`NVS_VERSION = 10`).
- **Keep-alive теперь работает при включённом Wi-Fi**: если радио уже активно (STA/подключённая сеть, веб-сайт, проверка/загрузка OTA или точка доступа), ESP-NOW-импульсы шлются поверх существующего Wi-Fi без разрыва соединения (мощность TX меняется на время импульса и восстанавливается). Если Wi-Fi выключен — как раньше, радио поднимается только на импульс и гаснет. В логе: `KA own/sta/ap ...`.
- Добавлен пункт корневого меню **«Лог»**: на экране мелким шрифтом 4×6 (8 строк × ~32 символа) показаны последние события с меткой времени `мм:сс` — загрузка, сон/пробуждение (`SLEEP`), импульсы keep-alive (`KA`), Wi-Fi/OTA (`WiFi`, `OTA`), сброс настроек. ВВЕРХ/ВНИЗ — прокрутка, НАЗАД — выход. Кольцевой буфер на 96 записей; те же строки дублируются в Serial.
- «Настройки устройства → Питание»: Keep-alive через короткие неблокирующие импульсы ESP-NOW (периодичность 5/10/20/30 с, длительность 100…1000 мс, мощность TX 8.5…19.5 дБм) — чтобы плата питания не отключалась в простое. По умолчанию включён: 20 с / 100 мс / 8.5 дБм.
- «Сброс настроек» полностью очищает сохранённые данные: настройки, счётчик, слоты, цель, таймер, Wi-Fi-сеть и URL обновлений; значения по умолчанию — звук включён, Wi-Fi/сайт/автообновление выключены, keep-alive включён (20 с / 100 мс / 8.5 дБм), спящий режим 30 мин, яркость и громкость клика на середине (3/5).
- Исправления: таймер с пресетом 00:00, включение цели при значении 0, ограничение шага сигнала 255, выключение радио при сбросе настроек.

## Build
Use PlatformIO with the existing environment. Recommended sequence:
Clean -> Build -> Upload.

## Wi-Fi / Web / OTA
- Настройки -> Веб-сайт (вкл) поднимает Wi-Fi, веб-дашборд и OTA.
- Настройки -> WI-FI -> OK открывает точку доступа `Knitting-Counter-Setup`
  (пароль `12345678`) для ввода логина/пароля сети. При отсутствии/неверных
  сохранённых данных она поднимается автоматически при включении Веб-сайта.
- Веб-дашборд: `http://<ip>/` (счётчик, настройки, батарея), обновление прошивки:
  `http://<ip>/update`.
- OTA из VSCode/PlatformIO: окружение `esp32-c3-supermini-ota`
  (пароль `knit2024`, порт `3232`, hostname `knitting-counter`). Впишите IP в
  `upload_port`.

