# Программный интерфейс, команды и вывод

[English](api.md) · [README](../README_RU.md) · [Примеры применения](../examples/README_RU.md)

Общий интерфейс управления и вывода подсистемы управления USB-накопителями и регистрации данных. Описана фактически реализованная версия v1.1.0 без привязки к конкретному дисплею, каналу передачи команд или датчику. Поставляемая Serial-консоль проверена на плате; для других интерфейсов нужен собственный код интеграции.

## 1. Независимые уровни

```text
Serial / кнопка / тачскрин / UART / сетевой обработчик
           ↓
executeCommand(input, out, mode) ИЛИ прямые функции API
           ↓
Файловый менеджер + регистратор + USB Host
           ↓
CommandResult / UsbStatus / данные в Print / события
```

Команда не зависит от того, введена ли она человеком. Функции C++ возвращают результат независимо от того, куда направляется текст. Никаких виртуальных нажатий клавиш или отправки команд в собственный Serial не требуется.

## 2. Результат

```cpp
struct CommandResult {
  CommandStatus status;  // Success, Error, Pending
  ErrorCode code;
  const char *message;
  bool hasValue;
  uint64_t value;
  bool ok() const;
};
```

- Success: операция завершена на уровне доступного API.
- Error: проверьте code, message содержит читаемое пояснение.
- Pending: запрос mount принят, но файловая система пока недоступна. Проверяйте usbIsMounted(), статус, либо событие USB_MOUNT_OK.
- ok() вернёт true только для Success. value интерпретируется по функции; проверяйте hasValue. message — строковый литерал со статическим временем жизни.

Пример из обработчика кнопки (вызывать в loop, не из ISR):

```cpp
CommandResult r = loggerStart();
if (r.ok()) {
  // Показать «Запись запущена».
} else {
  // Показать r.message; логика может учитывать r.code.
}
```

## 3. Прямые функции

| Функция | Результат |
|---|---|
| usbGetStatus() | UsbStatus: hostReady, localMounted, fsMounted, mounted, recording, ejected, mountFault, samples, attempts, mounts, losses, mismatches, attachEvents, detachEvents |
| usbIsMounted(), loggerIsRecording() | bool |
| loggerGetSampleCount() | uint32_t |
| loggerStart(), loggerStop() | CommandResult; start возвращает последний номер в value при новом запуске |
| usbRequestMount(), usbEject() | CommandResult; mount может вернуть Pending |
| usbCreateDirectory(path), usbRemoveDirectory(path) | CommandResult |
| usbRemoveFile(path), usbRenameFile(from,to) | CommandResult |
| usbFileExists(path) | value 1/0 (также для каталога); отсутствие и ошибка exists() могут быть неразличимы внутри библиотеки |
| usbFileSize(path) | value — размер в байтах |
| usbWriteText(path,text), usbAppendText(path,text) | value — записанные байты вместе с CRLF |
| usbListDirectory(path,out,mode) | записи в Print, value — число элементов |
| usbReadFile(path,out,mode) | поток данных в Print, value — число прочитанных байтов |

path/text — const char*. Для Arduino String используйте .c_str(). mode по умолчанию OutputMode::Text. API чтения не добавляет BEGIN/END, не загружает весь файл в RAM. Функции изменения блокируются при recording. Функции не печатают итоговый результат сами (кроме запрошенных данных списка/чтения); события managerService независимы.

Коды: None, InvalidCommand, InvalidArgument, InvalidPath, NotMounted, HostNotReady, MountFault, Busy, NotFound, IoError, SensorError, InvalidCsv, Limit. В JSON — имена заглавными буквами с подчёркиваниями. NotFound может означать невозможность открыть файл, а не только отсутствие; точная причина зависит от доступной информации FS. Возможные ошибки flush/close, доставки Print и окончания перечисления каталога не всегда доступны библиотеке — не считайте Success гарантией физической сохранности.

## 4. Команды

```cpp
CommandResult r = executeCommand("mkdir /DATA", Serial, OutputMode::Text);
CommandResult s = executeCommand("status", Serial, OutputMode::Json);
```

executeCommand принимает const char* или Arduino String и возвращает CommandResult. Передавайте одну команду без CR/LF, максимум 255 байт. Ключевое слово нечувствительно к регистру, пути и текст сохраняют регистр. Краевые пробелы текстовой команды удаляются. Для сохранения пробелов в содержимом используйте прямые функции.

| Команда | Значение |
|---|---|
| help, ping | Справка, PONG |
| status, diag | Состояние, счётчики диагностики |
| ls [dir] | Список, по умолчанию / |
| cat /file | Содержимое; текстовая консоль добавляет BEGIN/END |
| size /file, exists /file | Размер, наличие |
| mkdir /dir, rmdir /dir | Создание, удаление пустой папки |
| rm /file, mv /old /new | Удаление, переименование/перемещение |
| write /file text, append /file text | Перезапись/добавление строки с CRLF |
| start, stop | Регистратор |
| eject, mount | Размонтирование, запрос монтирования |
| mode json, mode text | Только Serial-консоль: переключение формата |

Любой другой интерфейс передаёт OutputMode непосредственно в executeCommand; команды mode не меняют глобальный режим через API. В JSON нет эха '>'. В текстовом режиме echo/BEGIN/END сохранены для Serial. Новые команды не исполняются при переполнении или тайм-ауте незавершённой строки 3 с.

## 5. JSON Lines

Каждая строка — отдельный JSON-объект. Пример (числа иллюстративные):

```json
{"type":"result","command":"ping","status":"success","code":"NONE","message":"PONG"}
{"type":"result","command":"size","status":"success","code":"NONE","message":"","value":26}
{"type":"result","command":"mount","status":"pending","code":"NONE","message":"USB mount requested"}
{"type":"result","command":"rm","status":"error","code":"NOT_MOUNTED","message":"drive not mounted"}
```

У команды один итоговый result; перед ним могут идти ноль или много data. ls возвращает name, size, directory; status/diag — счётчики и флаги 0/1. cat возвращает порции максимум 32 байта в hex, с offset от начала файла:

```json
{"type":"data","command":"cat","encoding":"hex","offset":0,"data":"48656c6c6f"}
{"type":"result","command":"cat","status":"success","code":"NONE","message":"","value":5}
```

Hex сохраняет произвольные байты, включая CR/LF, NUL и кавычки. При ошибке чтения часть данных уже могла уйти; проверяйте итоговый result и offsets. Это не протокол передачи с подтверждениями/повторами.

События (type=event) могут появляться между командами. Поля name, time_ms, message, samples, mounts, mount_attempts; в основном скетче событие SAMPLE_SAVED дополнительно содержит sample, uptime_ms и value; варианты для конкретных приложений могут добавлять собственные поля. Другие события: HOST_STARTED, HOST_ERROR, USB_MOUNT_OK, USB_MOUNT_LOST, USB_MOUNT_MISMATCH, USB_REMOVED, LOGGER_ERROR. Eject возвращает итог команды, не отдельное событие. Поток запуска ROM и отладка библиотек не форматируются менеджером.

## 6. Перенаправление вывода

```cpp
executeCommand("ls /", Serial2, OutputMode::Json);
setEventOutput(Serial2, OutputMode::Json);
```

Serial2 должен быть предварительно настроен на подходящие GPIO и скорость. Можно передать иной объект, реализующий Arduino Print. Команды и события могут направляться в разные приёмники; setEventOutput действует на последующие события. Приёмник должен жить всё время использования, не локальная временная переменная. muteEvents() отключает события, но не результаты команд. Переключение mode на Serial меняет формат событий только если они направлены в Serial.

## 7. Встраивание в собственный интерфейс

Скопируйте USB_Flash_Manager.h рядом со своим .ino. Пример собственного setup/loop (без обязательного Serial Monitor; ниже он оставлен для диагностики):

```cpp
#define USBFM_LM75 0  // Основной вариант с синтетическими данными в v1.1.0
#define USBFM_CUSTOM_SKETCH
#include "USB_Flash_Manager.h"

void setup() {
  Serial.begin(115200);
  managerBegin();
}
void onStartButton() {
  CommandResult r = loggerStart();
  // Передайте r.status, r.code и r.message интерфейсу дисплея.
}
void onStopButton() {
  loggerStop();
}
void loop() {
  managerService();    // вызывать регулярно
  // Здесь опрос тачскрина/кнопок и вызовы обработчиков.
  // UsbStatus s = usbGetStatus(); обновить экран из s.
  delay(5);
}
```

Подключение конкретного дисплея не требуется библиотеке. Обработчики в примере нужно привязать к вашей GUI-библиотеке. Вызывайте API и managerService только в одной задаче; передавайте запросы из других задач через очередь. Не вызывайте из прерывания, сетевого callback другой задачи или USB-callback. Длительные операции блокируют задачу; для сложного GUI понадобится организовать отдельную задачу-владельца менеджера и очередь запросов/ответов. Одновременный вызов методов FS с разных задач не поддерживается.

## 8. Источники данных конкретных приложений

В текущем релизе `loggerStart()` и `loggerStop()` управляют выбранным встроенным регистратором. Основной вариант примерно раз в секунду пишет синтетические отсчёты в `/measurements.csv`. Источник данных и схема CSV выбираются при компиляции. Приложения могут сохранять собственные текстовые данные через существующий файловый API с учётом состояния монтирования и защиты BUSY. Для нового источника в автоматическом регистраторе пока требуется адаптация реализации. Настраиваемого во время выполнения API источника, имени файла и интервала регистрации в v1.1.0 нет.

В дополнительном [примере LM75](../examples/LM75_USB_Logger/README_RU.md) включён вариант для измерения температуры (`USBFM_LM75 = 1`) с файлом `/temperature.csv`. Он добавляет `readTemperature(float &celsius)` (bool), команды `temp` и `scan` (адреса 0x48–0x4F), поле `temperature_c` в событиях отсчётов и событие `I2C_ERROR`. `temp` возвращает `temperature_c`, `scan` — `address` (десятичный) и `configured`. При новом успешном `start` возвращается последнее восстановленное значение номера в `value`; существующий CSV проверяется, нумерация продолжается. Это расширения конкретного примера, а не требования к общему файловому менеджеру. Ошибки датчика и некорректного CSV относятся к этому варианту.

## 9. Совместимость

Прежние команды сохраняют назначение. Теперь лишние аргументы отклоняются, неизвестная команда получает однозначный код, write проверяет количество байтов, обе версии запрещают мутации при записи; mount сообщает Pending. Формат текстовых диагностических сообщений не является стабильным машинным протоколом; для новых интеграций используйте API/JSON.
