# GENESIS PRO — журнал реализации

Дата: 15 декабря 2026
Рабочая ветка: feature/genesis-pro-roadmap-20261215
Цель: отдельный XEX для Xbox 360 FREEBOOT/RGH. Исходный V2 package не перезаписывать.

## Визуальный эталон

Утверждённый макет находится в Library asset «Космическая библиотека Genesis Plus GX.png» (1648×928). Отдельный фоновый исходник — «Космическая панорама: Земля и станция.png». Screenshot макета не использовать как background texture: в нём уже нарисованы UI-панели и текст.

Композиция, которую реализует frontend: шапка GENESIS PLUS GX и брендинг платформы; слева библиотека с ALL/MD/SMS/GG/SG-1000; выделение голубой рамкой и золотым маркером; справа карточка выбранной игры с превью, системой, регионом, ревизией, CRC32 и статусом; ниже быстрые настройки; внизу подсказки кнопок.

## Аудит HOME-PC

Установленный V2 каталог содержит default.xex, rarch_scene_skin.xur, retroarch.cfg, media, playlists, roms, savefiles, savestates и system. Это RetroArch-based пакет. Он не является отдельным GENESIS PRO frontend. Его не изменяли. В D:\03 - PROJECT находится другой проект STRONGHOLD-XBOX360; код GENESIS PRO размещается отдельно в этом репозитории.

## Принятые технические решения

- XEX: xsdk + Xenos GPU API, не desktop Vulkan/GLFW.
- UI: Dear ImGui через imgui-xenon / imgui_impl_xsdk.cpp.
- Display: 1280×720 через xsdk_present_open(XSDK_DISPLAY_720P).
- Фон: DDS BC1/DXT1, Xenos texture upload через xsdk_texture_create / xsdk_texture_upload_rows.
- ROM scanner: рекурсивный файловый обход, расширения из подтверждённого набора, CRC32.
- Метаданные, регион и ревизия показываются как неизвестные без подтверждённой базы.
- Для XEX core требуется статическая линковка. Отдельная .dll/.so через LoadLibraryA/dlopen не является вариантом консольной интеграции.
- SPIR-V и GLSL из пользовательского desktop-пайплайна нельзя считать готовыми Xbox 360 шейдерами без сборки xsdk/glslang/xost и Xenos-совместимого shader path.

## Реализация, добавленная в репозиторий

- src/menu/library_menu.c/.h — независимая модель фильтров, выделения, метаданных и расчёта геометрии 16:9/safe area.
- tests/library_menu_test.c — тесты фильтров, selection, неизвестной metadata и layout.
- src/library/rom_scanner.c/.h — рекурсивный ROM scanner с CRC32; .bin отображается с неизвестной системой, ZIP/CUE/32X не включены.
- src/menu/library_menu_imgui.cpp/.hpp — отрисовка по геометрии утверждённого макета, панели, категории, карточка, настройки и нижние подсказки.
- src/platform/xbox360/background_dds.cpp/.hpp — проверка DDS DXT1 и upload в Xenos texture.
- src/platform/xbox360/main.cpp — XEX entry, xsdk GPU/display, ImGui-XSDK, controller input и вызов меню.
- xbox360/CMakeLists.txt — отдельная сборочная цель GENESIS PRO.
- tests/rom_scanner_test.c — host-side test CRC32, вложенных каталогов и фильтра расширений.

## Корректировки присланных фрагментов

- RETRO_ENVIRONMENT_SET_PIXEL_FORMAT — environment command, не отдельный экспорт retro_set_pixel_format.
- retro_load_game принимает const retro_game_info*, а не (void*, size).
- У libretro joypad есть device/index/id; сдвиг bitmask по arbitrary id не является верной картой.
- StateManager нуждается в bounds/file-size checks, проверке каждого I/O вызова, version/CRC и atomic temp+rename.
- L3+R3 — фронт всей комбинации, не независимые фронты L3 и R3.
- Комментарий scale 320×224 → 3840×2160 с scale 6 арифметически не является максимальным scale 6; Xbox 360 4K не заявлять.
- CRT-Royale/Mega Bezel/xBR/HQx не считать совместимыми с Xenos до shader conversion/build и измерений frame time.

## Статус

| Компонент | Статус |
|---|---|
| Макет и отдельная космическая панорама найдены | Выполнено |
| V2 каталог проверен, оставлен без изменений | Выполнено |
| Модель UI и safe-area layout | Код добавлен; host test PASS |
| ROM scanner + CRC32 | Код добавлен; CRC32/nested scan host test PASS |
| ImGui-XSDK renderer / XEX entry | Код добавлен, XEX build не проверен |
| DDS DXT1 background loader | Код добавлен, binary asset и console test ещё нужны |
| Genesis Plus GX static core | Не выполнено |
| Игровой видеокадр и игровой звук | Не выполнено |
| SRAM / Save States / persistent config | Не выполнено |
| Фактические обложки и metadata database | Не выполнено |
| CRT / scanline / bilinear Xenos shader passes | Не выполнено |
| XEX build и реальная Xbox 360 проверка | Не выполнено |

Ни один каркас, статичный screenshot или desktop build не является доказательством готовности XEX. Закрытие — только после сборки, host tests и проверки на настоящей Xbox 360 FREEBOOT/RGH.
