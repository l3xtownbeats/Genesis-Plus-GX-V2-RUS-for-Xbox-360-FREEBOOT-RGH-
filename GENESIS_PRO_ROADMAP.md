# GENESIS PRO — утверждённое ТЗ и план реализации

**Версия документа:** 1.0  
**Дата:** 15 декабря 2026  
**Статус:** ТЗ утверждено владельцем проекта. Реализация и тесты выполняются по этапам; этот документ не означает, что перечисленные функции уже готовы.

## 0. Главная цель

Развить существующую русскую сборку Genesis Plus GX V2 в самостоятельный, удобный фронтенд **GENESIS PRO** для Xbox 360 FREEBOOT/RGH.

При включении пользователь сразу попадает в библиотеку игр. Большинство действий выполняется только геймпадом. В игре можно открыть стеклянное меню, не выходя в dashboard. Настройки и состояние библиотеки сохраняются.

Приоритеты:
1. Надёжный запуск поддерживаемых систем Sega.
2. Чёткое и удобное управление с Xbox 360 Controller.
3. Красивая библиотека с предоставленным космическим фоном, обложками и метаданными.
4. Стабильный рендеринг и звук в рамках аппаратных ограничений Xbox 360.
5. Совместимость, сохранения, состояния, быстрый запуск и понятная диагностика.

## 1. Платформа и архитектура — обязательное техническое решение

### 1.1 Целевая сборка

- Целевая машина: Xbox 360 с FREEBOOT/RGH/JTAG, запускающая неподписанные homebrew XEX.
- Результат: `default.xex` или `GenesisPro.xex` плюс каталоги конфигурации, шейдеров, обложек и данных.
- Основная консольная сборка должна использовать Xbox 360 Xenos и консольный SDK/toolchain, а не предполагать наличие Windows desktop API.

### 1.2 Стек для консоли

Основной выбранный путь — **xsdk + Xenos GPU API + imgui-xenon**:

- Сборка: xsdk toolchain `powerpc-xsdk-elf`, CMake toolchain `cmake/xsdk.cmake`, `xsdk_add_xex()`.
- GPU: xsdk GPU API, который работает непосредственно с Xenos. Не путать его с Vulkan 1.3 desktop.
- UI: Dear ImGui с Xbox 360 backend из `imgui-xenon`, файл `backends/imgui_impl_xsdk.cpp`.
- Контроллер: xsdk/XAM input; единая карта Xbox 360 Controller → frontend actions → core input.
- Аудио: xsdk `xsdk_audio_*` и PCM ring buffer, темп поддерживается синхронизацией аудио/видео.
- Файловая система: пути относительно XEX (`game:\\`) и доступные консольные диски (`hdd:\\`, `usb:\\` и др. после обнаружения).

Документация и зависимости:
- xsdk: https://github.com/xenosworks/xsdk
- Getting started: https://github.com/xenosworks/xsdk/blob/main/docs/GETTING_STARTED.md
- vulkan4xenon (отдельный Vulkan 1.0 subset, если понадобится): https://github.com/xenosworks/vulkan4xenon
- imgui-xenon: https://github.com/xenosworks/imgui-xenon/tree/xenon
- Genesis Plus GX: https://github.com/ekeeke/Genesis-Plus-GX

**Не использовать в Xbox 360 XEX target:** GLFW window, `imgui_impl_glfw`, `imgui_impl_vulkan`, desktop Vulkan 1.3, XAudio2 desktop, ALSA или стандартный Windows XInput runtime. Эти технологии допустимы только в отдельной desktop-preview сборке.

Если будет нужен desktop-прототип, он должен быть самостоятельным CMake target (`genesis_pro_desktop`) и не выдаваться за XEX/консольную сборку. Для него можно использовать GLFW + Vulkan SDK + ImGui GLFW/Vulkan backend.

### 1.3 Разделение слоёв

- `core/`: неизменённое или минимально адаптированное ядро эмуляции C; platform-independent.
- `platform/xbox360/`: XEX entry point, XAM, контроллер, filesystem, GPU, audio, timing.
- `frontend/ui/`: библиотека, карточка игры, настройки, overlay, звуки меню.
- `frontend/video/`: текстуры кадров, scaling, shader passes, фон и UI compositor.
- `frontend/audio/`: PCM ring buffer, микшер игры и интерфейса.
- `frontend/input/`: действия, маппинг, debounce/repeat, сочетания клавиш.
- `metadata/`: локальная база CRC/названий/платформ/регионов и пользовательские данные.
- `assets/`: фон, шрифты, звуковые эффекты, музыка, заглушки обложек.
- `config/`: JSON/INI-настройки пользователя и профиля.
- `tests/`: host-side unit tests, asset validation, ROM scanner tests, core integration checks.

## 2. Ядра эмуляции и поддерживаемые системы

### 2.1 Основное ядро Genesis Plus GX

Интегрировать Genesis Plus GX как эмуляционное ядро для:
- Sega Mega Drive / Genesis;
- Sega Master System / Mark III;
- Sega Game Gear;
- Sega SG-1000;
- Sega/Mega CD — при наличии требуемого BIOS и поддерживаемых образов диска; функцию нужно отдельно включить и проверить на консоли.

Реализация должна использовать API ядра для загрузки контента, генерации видеокадров, аудио samples, input и сохранения SRAM/state. Нельзя ограничиваться заглушкой `gpgx_core_load()`.

### 2.2 Расширение 32X

Genesis Plus GX не является ядром Sega 32X. Для 32X рассмотреть отдельный порт PicoDrive после оценки производительности и лицензии:
https://github.com/libretro/picodrive

Frontend должен выбирать ядро по системе, формату/metadata образа и доступности ядра. Не объявлять 32X поддерживаемым, пока отдельный core не собран и не проверен.

### 2.3 Точность и ревизии

- Цель — широкая совместимость с известными коммерческими, региональными, ревизионными, homebrew и unlicensed dumps, которые поддерживает ядро.
- Не обещать буквально «100% всех существующих ROM»: неизвестные/битые/неподдерживаемые дампы и периферия должны распознаваться и отображаться корректно.
- Использовать CRC32 для быстрой идентификации и локальную metadata database; добавлять название, регион, год, ревизию, контрольную сумму и статус совпадения только при наличии достоверной записи.
- Не угадывать регион, год или ревизию по одному имени файла, если данных недостаточно.
- Не включать copyrighted ROM или BIOS в поставку. Пользователь размещает свои легально полученные образы и BIOS.

## 3. Главное меню — основной макет

Сохранить визуальную концепцию предоставленного примера: космический фон, две основные стеклянные панели, неоновый акцент, золотой маркер выбора, карточка игры и подсказки геймпада.

### 3.1 Фон

- Использовать изображение, предоставленное владельцем проекта.
- Подготовить варианты 1280×720 и, только если реальный режим видеовыхода/память позволяют, 1920×1080.
- Сохранить пропорции; аккуратно обрезать/масштабировать под 16:9.
- Для XEX выбрать формат текстуры, который реально поддерживает renderer и GPU upload path; PNG можно хранить как исходный asset и декодировать при запуске/сборке.
- Не обещать 4K texture/rendering. Xbox 360 не является 4K-консолью.

### 3.2 Левая панель — список игр

- Главный экран сразу открывает библиотеку.
- Вертикальная навигация: левый стик и D-pad.
- Выбранная строка: пульсирующее неоновое свечение, яркая рамка и золотой указатель `▶`.
- Плавный инерционный scroll с ограничением границ, easing и delta-time.
- Ввод должен иметь deadzone и задержку автоповтора; одно удержание стика не должно прокручивать весь список за один кадр.
- LB/RB — переключение фильтра/категории.
- Поддержать сортировку: A–Z, система, регион, недавно запущенные, избранное.
- Обрабатывать вложенные папки, регистр расширений, недоступные файлы и повторный скан.
- Использовать виртуализацию списка для больших коллекций.
- Обложки загружать из локальной папки covers/cache по стабильному ID/CRC; при отсутствии показывать стильную placeholder-карточку.

### 3.3 Правая панель — карточка игры

Отображать:
- обложку или placeholder;
- название игры и систему;
- регион, год, ревизию — при наличии подтверждённой metadata;
- CRC32 и результат идентификации;
- количество save states, наличие SRAM;
- избранное/последний запуск.

FPS, скорость эмуляции и аудиостатус показывать в игровом HUD/overlay, где их можно измерять. В библиотеке не выводить фиктивный FPS.

### 3.4 Быстрые настройки

Базовые параметры:
- Video filter: Nearest / Bilinear / Scanlines / CRT light / доступные лёгкие пресеты.
- Scaling: Original aspect / Integer scale / Fit / Stretch.
- Aspect: Original 4:3 по умолчанию; 16:9 только как пользовательский режим.
- Core audio: точный режим YM2612/OPN2, если ядро/порт действительно предоставляет такой выбор; SN76489 и региональные настройки — через соответствующие параметры core.
- Region: AUTO / NTSC-U / NTSC-J / PAL только когда параметр поддерживается.
- Speed: 100% по умолчанию; turbo/slow-motion как отдельные режимы.
- Rewind — опционально, выключен по умолчанию, с предупреждением о расходе памяти/CPU.

### 3.5 Подсказки геймпада

Нижняя строка:
- A — запуск/подтверждение;
- B — назад;
- левый стик / D-pad — навигация;
- LB/RB — фильтр или категория;
- L3+R3 одновременно — открыть/закрыть игровой overlay;
- START — быстрое сохранение состояния (с индикацией выбранного слота);
- BACK — возврат/закрытие подменю в соответствии с контекстом.

Не перехватывать Guide без крайней необходимости; комбинация L3+R3 должна быть edge-triggered и не вызывать повторное открытие каждый кадр, пока кнопки удерживаются.

## 4. Стеклянный UI и анимация

- Полупрозрачные тёмно-синие/фиолетовые панели, скругления и тонкая светящаяся рамка.
- Внутренняя неоновая подсветка выбранного элемента.
- Верхний блик на панели и мягкий градиент.
- Псевдо-glass реализовать композицией: заблюренный/затемнённый background layer + полупрозрачный panel fill + highlight/border. Alpha alone не является blur.
- Blur должен быть лёгким и опциональным; если отдельный blur pass слишком дорог, использовать подготовленную размытую текстуру панели/фона.
- В игре тот же стиль поверх кадра эмуляции. Overlay не должен останавливать звук; игра должна быть корректно приостановлена или продолжена согласно выбранной UX-настройке.
- Анимации: slide/fade открытия, плавная прокрутка, мягкий highlight pulse, без чрезмерного постоянного overdraw.

## 5. Игровой overlay

Вызов: L3+R3 одновременно. Overlay обязан содержать:
- Resume;
- Reset game;
- Save state / Load state и выбор слота;
- Save SRAM (или автоматическая/безопасная запись);
- Video: shader, aspect, integer scaling, overscan;
- Audio: volume, audio mode, mute;
- Controls: player 1/2 mappings;
- Game/Core options;
- Return to library.

Все операции сохранения должны быть атомарными или иметь резервную копию, где это возможно. При выходе/сбросе не терять SRAM незавершённой сессии.

## 6. Видео и честное качество изображения

### 6.1 Реальные ограничения

- Целевое внутреннее разрешение UI/render path: начать с 1280×720 и подтвердить на реальной консоли.
- Вывод 1920×1080 можно включать только после проверки реального видеорежима и стабильности. При необходимости это будет upscale из более низкого внутреннего разрешения.
- Настоящий 3840×2160 (4K) рендер на Xbox 360 не обещается и не является критерием сборки.
- Для пиксель-арта «4K-like» означает целочисленное масштабирование, правильный aspect ratio и качественный CRT эффект в разрешении, доступном консоли.

### 6.2 Порядок фильтров

1. Point/Nearest — эталонная чёткость и минимальная нагрузка.
2. Integer scaling — без дробного размытия; проверить режимы NTSC/PAL и разные размеры кадров.
3. Bilinear — отдельный переключаемый режим.
4. Scanlines / лёгкий shadow mask / лёгкий CRT shader — отдельные бюджетные пресеты.
5. xBR/xBRZ/HQx или сложные CRT эффекты — только после портирования/снижения точности/разрешения и измерений на Xenos.

CRT-Royale и Mega Bezel — тяжёлые desktop shader pipelines. Не объявлять их совместимыми с Xbox 360 без фактической адаптации к Xenos shader toolchain и замера frame time. Сначала реализовать лёгкий CRT-style preset, затем исследовать более сложные варианты.

### 6.3 Синхронизация

- Кольцевой видеобуфер с корректной блокировкой/двойной или тройной буферизацией.
- Fence/синхронизация по API Xenos/SDK; не переносить Vulkan fence концепт напрямую без backend.
- Frame pacing и audio-driven timing с контролем underrun/overrun.
- FPS/frametime измерять, не выводить заранее заданные значения.

## 7. Аудио

- Игровой звук — из core samples → PCM ring buffer → xsdk audio output.
- Поддерживать стабильную частоту вывода 48 kHz, если так требует SDK output backend; корректно ресемплировать core output.
- Отдельные микшируемые каналы для игры, фоновой музыки меню и UI SFX.
- Опции: музыка меню ON/OFF, UI sounds ON/OFF, volume music/SFX/game.
- Навигация — короткий click/tick; запуск — select; возврат — back.
- Музыка не должна продолжать расходовать CPU при отключённой настройке.
- RMS/level meter строить по реально доступному PCM tap/ring buffer; не пытаться читать PCM напрямую из ma_engine, если miniaudio не используется.
- miniaudio не считать автоматически совместимым с Xbox 360: для консольной сборки нужен проверенный port/backend либо xsdk audio path.

## 8. Форматы и сканер ROM

Начальный список расширений сверить с возможностями конкретного core build:
- Mega Drive/Genesis: .md, .bin, .gen, .smd;
- Master System: .sms;
- Game Gear: .gg;
- SG-1000: поддерживаемые core форматы;
- Sega/Mega CD: .cue и связанные BIN/ISO/образные файлы, плюс BIOS; поддержка должна быть включена и проверена отдельно;
- ZIP/7z — только если в сборку включена поддержка распаковки/архивного доступа. Не показывать архив как запускаемый, если core не может открыть его.

Исключить директории savefiles, savestates, covers, system, cache из обычного списка ROM. Сортировать нечувствительно к регистру и стабильно. Не считать каталоги ROM игрой. Обеспечить ручное добавление/исключение путей.

## 9. Настройки и сохранение

- Сохранять настройки в `config/settings.ini` или JSON, формат выбрать один и документировать.
- Настройки сохранять при изменении с debounce и при штатном выходе.
- Сохранять selected game, сортировку, фильтр, shader preset, scaling, audio volumes, controls, region, last used save-state slot.
- Сначала писать временный файл, затем атомарно переименовывать; при ошибке не затирать последнюю рабочую конфигурацию.
- Конфигурация должна иметь version/schema version и миграцию старых форматов.
- Не хранить BIOS/ROM в settings, только пути.

## 10. Лицензии и third-party notices

Перед включением любого upstream core сохранить его полную лицензию и выполнить условия распространения.

Genesis Plus GX upstream `LICENSE.txt` содержит некоммерческое ограничение и условие о включении полного исходного кода изменённой версии в распространение. Это нужно соблюдать при любых бинарных пакетах и публикациях. В том же файле отдельно перечислены лицензии отдельных компонентов (например, Nuked OPN2, Tremor, minimp3). Проверить и сохранить все соответствующие notices.

Не продавать/не включать коммерческое предложение на основе Genesis Plus GX, не предоставив правовой проверки лицензионных условий. Лицензии imgui-xenon/xsdk/vulkan4xenon и любых дополнительных библиотек хранить отдельно. Не распространять proprietary BIOS/ROM.

## 11. Структура итогового проекта

Ориентировочная структура (состав уточняется при реальном подключении upstream source):

```
genesis-pro/
├── CMakeLists.txt
├── cmake/
│   └── xbox360-xsdk.cmake
├── core/
│   ├── genesis-plus-gx/       # upstream source + patches + notices
│   └── picodrive/             # отдельное ядро для 32X, только при успехе порта
├── platform/xbox360/
│   ├── main.cpp
│   ├── video/
│   ├── audio/
│   ├── input/
│   └── filesystem/
├── frontend/
│   ├── ui/
│   ├── library/
│   ├── metadata/
│   └── config/
├── assets/
│   ├── background/
│   ├── covers/
│   ├── fonts/
│   ├── music/
│   └── sfx/
├── shaders/
│   ├── nearest/
│   ├── scanline/
│   └── crt-lite/
├── system/                    # пустой каталог; BIOS кладёт владелец
├── roms/                      # пустой каталог; ROM кладёт владелец
├── savefiles/
├── savestates/
├── tests/
├── LICENSES/
└── README.md
```

## 12. Этапы реализации

### Stage 0 — аудит и безопасная подготовка
- Зафиксировать исходную V2 сборку и сделать резервную копию.
- Инвентаризировать `default.xex`, `retroarch.cfg`, `rarch_scene_skin.xur`, media/shaders, core binaries, assets и папки data.
- Проверить toolchain xsdk, доступный build host, свободное место и текущие фоновые задания.
- Не перезаписывать исходный V2 пакет; GENESIS PRO собирать в отдельном каталоге/ветке.
- Сохранить upstream license/third-party notices.

**Выход:** аудит-отчёт и воспроизводимая среда сборки.

### Stage 1 — ROM scanner и library model (host tests)
- Реализовать recursive scanner, file extension registry, path model, stable sorting.
- Добавить test fixtures для форматов и edge cases.
- CRC32/metadata lookup, неизвестные поля отображать как Unknown.
- Реализовать covers lookup и placeholder.

**Выход:** рабочая модель библиотеки с тестами.

### Stage 2 — core adapter: Genesis Plus GX
- Подготовить upstream core и patchset для xsdk/PowerPC.
- Скомпилировать core как статическую библиотеку (или корректную статически линкуемую группу объектов).
- Создать API: init/deinit, load/unload content, run frame, video callback/framebuffer, audio batch, input state, reset, serialize/unserialize, SRAM read/write.
- Проверить ROM load и first-frame на тестовой ROM/homebrew; проверить аудио и ввод.

**Выход:** минимальный XEX, который запускает игру через core и пишет лог.

### Stage 3 — базовый Xenos renderer
- Открыть GPU/present API xsdk.
- Создать texture/framebuffer для native core frame.
- Upload frame и вывести Nearest/integer scale с aspect ratio.
- Добавить letterbox/pillarbox, vsync/frame pacing, resize/output mode.
- Проверить frame boundaries и отсутствие GPU stalls.

**Выход:** стабильный вывод игры с пиксельно-точным nearest.

### Stage 4 — audio/input/save
- Подключить PCM ring buffer и xsdk audio output.
- Добавить core input и mapping Xbox controller.
- L3+R3 edge-detected overlay hotkey; deadzone/repeat controls.
- SRAM и state save/load; атомарная запись и проверка после перезапуска.

**Выход:** игра с корректным управлением, звуком и сохранениями.

### Stage 5 — GENESIS PRO UI
- Подключить imgui-xenon backend.
- Создать главное меню со списком игр сразу после запуска.
- Левый стик/D-pad, A launch, B back, LB/RB categories, START quick state.
- Реализовать неоновую подсветку, золотой маркер, правую карточку, быстрые настройки и нижние подсказки.
- Подключить предоставленный космический background и glass panels.
- Вынести повторяющиеся UI colors/metrics в theme config.

**Выход:** визуальная структура соответствует утверждённому макету.

### Stage 6 — overlay, анимации и audio UI
- Overlay на L3+R3 поверх игры.
- Smooth scroll, slide/fade, highlight pulse.
- Settings pages: Video, Graphics, Colour, Audio, Controls, Game & Saves, System.
- miniaudio не предполагать на Xbox 360: UI SFX/music через проверенный audio backend.
- RMS meter только при реальном PCM tap.
- Персистентные настройки.

**Выход:** полный UI + overlay с сохранением параметров.

### Stage 7 — shader presets и оптимизация
- Nearest + integer scale — обязательный baseline.
- Scanline/light CRT pass — затем shadow mask/bloom budget.
- Сложные xBR/HQx/CRT-Royale/Mega Bezel — только после портирования и измерений.
- Профилировать GPU/CPU time, memory, audio underruns; добавить quality presets Low/Medium/High.
- Проверять, что shader compile/cache path не блокирует игру.

**Выход:** набор проверенных пресетов с замерами на реальной консоли.

### Stage 8 — тестирование и пакетирование
- Проверить на реальной FREEBOOT/RGH консоли; Xenia использовать только для вспомогательных smoke tests, не как окончательный критерий.
- Матрица тестов по системам, форматам, region, save/load, controller, audio, shader.
- Длительный run test, переходы в dashboard/Guide, ошибки чтения USB/HDD.
- Поставить README, полный исходный код и лицензии в соответствии с upstream licenses.
- Собрать XEX, data folders и чистый install package.
- Сформировать release checklist и known issues.

**Выход:** проверенный пакет GENESIS PRO для FREEBOOT/RGH с исходниками и документацией.

## 13. Критерии приёмки

Релиз можно объявлять готовым только когда:
1. XEX запускается на реальной Xbox 360 FREEBOOT/RGH.
2. Главное меню отображает библиотеку ROM сразу и реагирует на все назначенные действия контроллера.
3. Из библиотеки запускается тестовая игра для каждой заявленной системы.
4. Видеокадр идёт стабильно с правильным aspect ratio и nearest/integer scaling.
5. Игровой звук стабилен, без постоянных underruns/pops.
6. L3+R3 открывает/закрывает overlay без повторных срабатываний.
7. SRAM и save states сохраняются/загружаются после полного перезапуска.
8. Настройки сохраняются и восстанавливаются.
9. Метаданные/CRC не выдумываются; неподдерживаемые и повреждённые образы сообщают причину.
10. Все поставляемые исходники и бинарные компоненты сопровождаются необходимыми лицензиями/notices.
11. Ни одна функция или система не помечается «поддерживается», пока она не прошла тест.

## 14. Уже известное состояние исходного каталога

Путь, указанный владельцем:
`C:\\Users\\L3XTOWN\\Desktop\\Genesis Plus GX V2 RUS XBOX360`

На момент первичной проверки в корне были:
- `default.xex`;
- `rarch_scene_skin.xur`;
- `retroarch.cfg`;
- `sram`;
- каталоги `media`, `playlists`, `roms`, `savefiles`, `savestates`, `system`.

В проверенном `retroarch.cfg` были shader paths на `game:\\media\\shaders\\stock.cg`, включены rewind, smooth/soft filter, FBO scale 2 и 16:9 aspect. Это конфигурация существующей V2 сборки, а не доказательство наличия новых CRT-Royale/xBR shader presets или нового собственного frontend.

**Важно:** не удалять и не переписывать существующую V2 установку без резервной копии и отдельного подтверждения. GENESIS PRO строить отдельно, пока новая сборка не пройдёт критерии приёмки.

## 15. Первые конкретные действия

1. Полный read-only аудит V2 каталога: core DLL/XEX modules, shader assets, skin files, ROM scanner, settings, save paths.
2. Сверить xsdk и imgui-xenon prerequisites на HOME-PC; не менять/останавливать уже идущие независимые сборки без необходимости.
3. Подготовить новый каталог проекта `GenesisPro` отдельно от V2 package.
4. Получить исходный Genesis Plus GX, сохранить `LICENSE.txt` и список third-party components.
5. Сделать маленький XEX proof-of-concept: init xsdk → ImGui-XSDK sample UI → controller → log → shutdown.
6. Затем подключить core и вывести один рабочий кадр; только после этого расширять UI и эффекты.

---

## Подтверждённые источники

- Genesis Plus GX upstream: https://github.com/ekeeke/Genesis-Plus-GX
- Genesis Plus GX license: https://github.com/ekeeke/Genesis-Plus-GX/blob/master/LICENSE.txt
- xsdk: https://github.com/xenosworks/xsdk
- xsdk getting started: https://github.com/xenosworks/xsdk/blob/main/docs/GETTING_STARTED.md
- xsdk console parity: https://github.com/xenosworks/xsdk/blob/main/docs/PARITY.md
- imgui-xenon integration notes: https://github.com/xenosworks/imgui-xenon/blob/xenon/docs/README-xsdk.md
- vulkan4xenon support/limits: https://github.com/xenosworks/vulkan4xenon/blob/main/docs/SUPPORT.md
- PicoDrive upstream: https://github.com/libretro/picodrive
