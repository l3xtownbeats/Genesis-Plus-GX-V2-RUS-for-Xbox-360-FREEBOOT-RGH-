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


## Дополнение — повторная проверка CI и аудит Xbox 360 skin

### Host CI — результат исправления теста

- Первый запуск скомпилировал оба модуля, но упал на некорректном assertion теста: снятая с выбора игра должна оставаться видимой в списке.
- Тест исправлен: теперь он проверяет появление нового выбранного названия «Alex Kidd».
- Повторный GitHub Actions run **49580220907 завершился SUCCESS**. Успешны оба compile step и оба test step: library_menu_test и library_menu_render_test.
- Строгие флаги: -std=c99 -Wall -Wextra -Werror -pedantic.
- Run: https://github.com/l3xtownbeats/Genesis-Plus-GX-V2-RUS-for-Xbox-360-FREEBOOT-RGH-/actions/runs/49580220907

Это подтверждает только host-side модель/контракт рендеринга. Xenos compiler, XDK/XUI compiler, XEX build и тест на консоли этим CI не проверялись.

### Дополнительные сведения из установленного пакета

В каталоге media обнаружены:
- rarch_scene_skin.xur — бинарная XUI сцена;
- media/hd/rarch_main.xur, rarch_filebrowser.xur, rarch_settings.xur, rarch_quickmenu.xur и другие HD-сцены;
- соответствующие SD-сцены в media/sd;
- Screenshot_68.png, шрифт и XPR asset;
- media/shaders содержит .cg, .cgp, .inc, включая nearest.cgp, bilinear.cgp, scanline.cg, new-xbr.cg, crt-royale-ntsc-320px-composite.cgp, HQx/xBR и другие пресеты.

Сигнатура первых четырёх байт основного skin — XUIB; ресурс бинарный, не редактируемый текстовый файл. В retroarch.cfg текущая конфигурация использует stock.cg как основной/второй shader, FBO scale 2×, smooth filtering, aspect 1.7778 и viewport 1280×720. menu_texture_path пустой. custom_bgm_enable включён в исходном cfg; его не меняли.

**Вывод:** имеющийся пакет работает через XUI/XUR scenes и Cg shader files. Предложенные GLSL/SPIR-V файлы и Vulkan pipeline нельзя просто положить в media/shaders и ожидать, что текущий default.xex их загрузит. XUR нельзя безопасно редактировать как обычный XML/PNG: нужны исходники XUI и поддерживаемый Xbox UI Tool/XDK или отдельный frontend/XEX.

### Защита исходной V2

- Каталог содержит default.xex и пользовательские каталоги ROM/SRAM/Save States.
- Git metadata в каталоге отсутствует.
- Ни default.xex, ни rarch_scene_skin.xur, retroarch.cfg, roms, savefiles или savestates не изменялись.
- Следующая операция на HOME-PC — только проверка наличия XUI compiler/XDK и создание отдельного staging-каталога после read-only аудита; никаких замен текущих XEX/XUR без резервной копии и проверки.

### Следующие шаги

1. Проверить наличие XUI compiler/XDK на HOME-PC; текущий результат этой проверки пока не получен.
2. Определить, есть ли исходники XUI для имеющихся XUR-сцен. Если нет — не пытаться редактировать бинарный XUR наугад.
3. Дальше выбрать между воспроизводимой XUI skin-сборкой для текущего XEX и отдельным GENESIS PRO XEX на xsdk/Xenos/imgui-xenon.
4. Перенести renderer callbacks в выбранный реальный backend и сделать первый экран на консоли.


## 15. Утверждённый эталон интерфейса — точное воспроизведение

**Зафиксировано после повторного подтверждения владельцем:** предоставленный screenshot является базовым и неизменяемым визуальным ориентиром GENESIS PRO. Цель — максимально точное воспроизведение структуры и визуальной иерархии на Xenos в 1280×720. Это не требование вставить screenshot как фон и не разрешение рисовать фиктивные системные данные.

### Геометрия 16:9

В src/menu/library_menu.c обновлены относительные координаты:
- бренд и платформенные логотипы в верхней строке;
- левая стеклянная библиотека занимает 48% ширины canvas;
- правая карточка игры занимает 42.7% ширины canvas;
- между панелями оставлен визуальный отступ;
- справа крупная область cover preview, затем title, четыре строки metadata, быстрые настройки и статус;
- нижняя панель управления отделена от обеих основных панелей.

Для 1280×720 это рассчитано через общий 16:9 canvas и safe area, а не закреплено в абсолютных координатах, поэтому сохраняется при 720p и близких 16:9 разрешениях.

### Визуальные детали

В src/menu/library_menu_imgui.cpp:
- панели стали более прозрачными, с верхним бликом и cyan outline;
- слева выделение игры обведено пульсирующей cyan рамкой с золотым треугольным указателем;
- системные теги MD/SMS/GG/SG-1000 отображаются справа от строки;
- справа показывается реальная cover texture, если доступен DDS-файл по CRC32; иначе отображается placeholder;
- быстрые настройки показывают Nearest, Integer, Bilinear, Scanlines, CRT-Royale и Mega Bezel;
- добавлены цветные значки A/B и плашки LS, L3, R3, LB, RB в нижней полосе;
- удалён длинный диагностический status message из панели настроек, чтобы содержимое не выходило за макет.

### Проверка

- tests/library_menu_test.c усилил assertions: ширины обеих панелей, отсутствие их пересечения, попадание preview внутрь правой карточки.
- GitHub Actions run 49597700077 — menu model tests: SUCCESS.
- GitHub Actions run 49597700064 — host tests, включая ROM scanner и подготовку DXT1 DDS: SUCCESS.
- XEX build run 49597700208 на commit 377fe66b314751e2a201d42c0ebf1daeac602aad запущен; PowerPC toolchain ещё выполняется. Итоговый XEX на момент записи не подтверждён.

### Не подменять реальное состояние красивой картинкой

Пока Genesis Plus GX core не связан с frontend:
- игра не объявляется готовой к запуску;
- регион и ревизия остаются «НЕ ОПРЕДЕЛЕНО», пока нет проверенной базы;
- CRT-Royale и Mega Bezel присутствуют в UI и shader source build, но не считаются активными до runtime binding и Xenos test;
- статус «ГОТОВ К ЗАПУСКУ» не выставляется фиктивно.

**Базовый визуальный макет утверждён. Текущая задача — добиться паритета по композиции, не фальсифицируя данные или работу ещё не подключённых модулей.**


## 16. Новая high-quality PNG-версия эталона библиотеки — 15 декабря 2026

Получен и проверен файл `GENESIS_PRO_library_max_quality.png`:
- Формат PNG, RGB, 1672×941 px.
- Размер: 1,804,568 байт.
- SHA-256: `41ccc7e77dad9dc94a8304e6cc5417ec99189bb0081b24bd18facfbfd6328176`.

**Назначение:** полный composite screenshot — единственный визуальный эталон композиции меню, панелей, логотипов, карточки игры и нижней полосы. Его нельзя назначать фоновым изображением XEX: иначе статичные панели и демонстрационные подписи будут накладываться на интерактивный интерфейс. Чистая космическая панорама остаётся отдельным background asset.

### Размеры, снятые с нового эталона

Ориентировочные нормализованные границы относительно всего изображения:
- Левая библиотека: x≈8.7%, y≈14.2%, w≈38.6%, h≈54.2%.
- Правая карточка: x≈63.8%, y≈14.0%, w≈31.6%, h≈71.7%.
- Нижняя полоса: x≈1.3%, y≈89.8%, w≈96.0%, h≈5.6%.

Эти пропорции заметно уже текущей кодовой геометрии (левая панель 48%, правая 42.7%). Следующее изменение layout должно сверять все координаты относительно safe-area canvas, сохраняя широкий открытый промежуток между панелями и видимость консоли/геймпада на фоне.

Демонстрационные значения из изображения (название игры, CRC, регион, ревизия, количество игр и статус READY) не копировать как статические runtime-данные. Runtime должен брать их из ROM scanner/core и показывать неизвестные значения, когда данных нет.

### Статус интеграции файла

PNG проверен в текущем рабочем сеансе и используется как визуальный ориентир. Сам бинарный файл пока не подтверждён в Git-дереве репозитория; целевой tracked path — `assets/reference/menu_mockup_approved.png`. До появления файла по этому пути его нельзя считать добавленным в репозиторий. Исходный V2 package не изменяется.

### Сборка

На момент записи XEX workflow run `49597700208` всё ещё выполняет шаг Build PowerPC XSDK toolchain. Runtime build, XEX link/package, artifact verification и upload ещё не завершены. Кодовые файлы меню не меняются в ходе этого workflow.


## 17. GENESIS PRO modular UI PNG asset pack — 15 December 2026

Created a separate, transparent PNG asset kit to support the approved interactive menu design.

### Generated assets

- 37 PNG files in total, including the approved screenshot reference copy.
- 36 modular transparent RGBA UI elements:
  - glass panel variants, cover frame, bottom hints bar, selected-row glow/frame, active and idle category tabs;
  - Xbox face-button badges A/B/X/Y and controller keycaps LS/RS/LB/RB/L3/R3/START/BACK;
  - cyan line icons: folder, search, favorite, save, settings, filter, disc, controller, play, info, region and back;
  - status lamps: ready, warning, unknown and error.
- Artwork rendered with 3× supersampling and Lanczos downsampling.
- Panel assets are intended for nine-slice/proportional scaling; labels and ROM metadata remain dynamic text, not baked into images.
- Full approved mockup is included in `reference/menu_mockup_approved.png` strictly for visual comparison, not as the live background texture.

### Local deliverables

- Archive: `GENESIS_PRO_UI_ASSET_PACK.zip` (2,322,315 bytes).
- Preview: `GENESIS_PRO_UI_ASSET_PREVIEW.jpg`.
- Asset root: `GENESIS_PRO_UI_ASSET_PACK/`.
- Includes README and SHA-256 manifest for every PNG.

### Integration status

The kit is created and visually inspected in the working session. It has **not yet been imported into the Git repository** or wired into the ImGui/Xenos runtime. Before runtime use, copy the modular PNGs to `assets/ui/` (reference remains under `assets/reference/`) and add/verify texture loading, alpha blending, lifetime management and path packaging in the XEX build. Host-side generation is not proof of Xenos texture compatibility or target performance.

No changes were made to the original Genesis Plus GX V2 runtime package. The active XEX workflow was left untouched.


## 18. Исправление XEX CI и повторная сборка — 15 декабря 2026

### Причина предыдущего сбоя

Workflow run `49597700208` завершился на CMake configure: после аргумента `-DXSDK_GLSLANG=...` в shell-команде оставался лишний обратный слеш. Bash передал одиночный символ `\` как лишний путь, а следующая строка `-DCMAKE_BUILD_TYPE=Release` попыталась выполниться как отдельная команда. PowerPC toolchain и xsdk к этому моменту уже собирались успешно.

### Исправления

- Убран лишний escape в многострочной CMake-команде.
- В XEX workflow добавлена установка Pillow и генерация 36 PNG UI assets перед конфигурацией.
- Проверка перед публикацией теперь требует не только XEX, но и `assets/ui/manifest.json` и 36 PNG.
- Artifact переименован в package и включает XEX вместе с runtime assets.
- Host CI теперь запускает `tests/test_generate_ui_assets.py`.

### Проверка

- Host run `49605204945`: **SUCCESS**. Подтверждены CMake configure/build, CTest, DDS preparation tests и transparent UI asset generator test.
- XEX run `49605185045`: на момент записи успешно завершены install dependencies, checkout xsdk/imgui, PowerPC toolchain build, xsdk build, UI asset generation и CMake configure. Шаг Link and package XEX выполняется; итоговый XEX и артефакт ещё не подтверждены.
- XEX run: https://github.com/l3xtownbeats/Genesis-Plus-GX-V2-RUS-for-Xbox-360-FREEBOOT-RGH-/actions/runs/49605185045
- Host run: https://github.com/l3xtownbeats/Genesis-Plus-GX-V2-RUS-for-Xbox-360-FREEBOOT-RGH-/actions/runs/49605204945

**Важно:** успешный host CI не подтверждает запуск XEX на настоящей консоли. Даже успешная линковка подтвердит только сборку артефакта; runtime Genesis Plus GX core, игра, звук, сохранения и проверка железа остаются отдельными критериями приёмки.


## 19. Первый успешный Xbox 360 XEX package — 15 декабря 2026

### Build #21 — SUCCESS

- Workflow run: `49605707353`.
- Commit: `f51afd4038cdbabeea750bf5276178e60312e25e`.
- XEX: `genesis_pro.xex`, 2,605,056 bytes (2.5 MiB).
- Assets beside XEX: 36 transparent RGBA PNG files, manifest and README; reported runtime assets directory size 576 KiB.
- Artifact: `genesis-pro-xbox360-package`, ID `16910248336`, 1,613,414 bytes compressed.
- Artifact SHA-256: `37a9f273def3640ff1bbd52b16def8b6398ad8cfafca680d8e03400c429419e0`.
- Verify step confirmed non-empty XEX, manifest and exactly 36 PNG assets.
- Link: https://github.com/l3xtownbeats/Genesis-Plus-GX-V2-RUS-for-Xbox-360-FREEBOOT-RGH-/actions/runs/49605707353

### What this proves

- PowerPC XSDK toolchain builds.
- xsdk runtime and shader compiler build.
- Selected lightweight shader sources pass xost.
- CMake configure, C++/C compilation, link and XEX packaging succeed.
- UI PNG generator runs inside the build pipeline and assets are copied beside the XEX.

### Remaining limitations — do not classify as final release

- The executable is a frontend shell; Genesis Plus GX static core is not yet linked.
- `game_active` remains false; A/Launch logs the missing core instead of starting a ROM.
- SRAM, save states, active game video/audio callbacks and overlay actions are not implemented.
- The generated PNG UI assets are packaged but not yet loaded by the runtime renderer; the current renderer still draws vector UI.
- The clean background DDS is still absent from the artifact; frontend uses its procedural fallback background.
- The light CRT shader is compiled, but no runtime shader pass is connected. CRT-Royale and Mega Bezel source files are excluded from required XEX build because xost rejected the heavy Royale variant at 114 pixel registers against the Xenos limit of 64.
- A real Xbox 360 FREEBOOT/RGH boot test is still required.

The downloaded local ZIP and extracted XEX are delivery copies of this artifact, not evidence of console execution.


## 20. Статическое ядро Genesis Plus GX — интеграция начата

- Upstream закреплён на commit `51348f65738b0c75f4b8b4488fbc67645e3769af` из `libretro/Genesis-Plus-GX`.
- Используется официальный Xenon target из `Makefile.libretro`: `genesis_plus_gx_libretro_xenon360.a`.
- Добавлен Git submodule и сохранена полная upstream-лицензия `LICENSE.txt` с bundled component notices.
- XEX workflow собирает архив через upstream `platform=xenon`, используя PowerPC XSDK `CC/CXX/AR`.
- CMake импортирует статический архив; frontend вызывает `retro_api_version()` через отдельный C++ link-check shim.
- Полный pinned source tree копируется рядом с XEX для сохранения исходников и notices.

**Лицензионное ограничение:** основная лицензия Genesis Plus GX запрещает продажу и использование в коммерческом продукте/деятельности. Сборка с этим ядром предназначена только для некоммерческого использования; при распространении изменённой сборки требуется сохранять полный исходный код и notices.

**Статус на момент записи:** submodule/build/link integration подготовлены. До успешного CI это ещё не считается подтверждённой статической линковкой. ROM lifecycle, environment/video/audio/input callbacks, SRAM/save states и тест консоли остаются открытыми.


## 21. Core build command correction — 15 December 2026

- XEX run `49608275141` confirmed the pinned Genesis Plus GX submodule checkout and XSDK build succeeded.
- The core build step stopped before compiler invocation because line continuations in the workflow contained two literal backslashes. Bash consumed them as an escaped backslash and Make received `\\` as an extra target (`No rule to make target \\\\`).
- Corrected the Makefile command to use one shell continuation backslash per line. No upstream source files or compiler flags have been changed.
- Next CI run will verify actual Xenon core compilation and static link. The static core is not yet marked built.


## 22. Standalone static core IO dependency fix — 15 December 2026

The Genesis Plus GX Xenon archive compiled successfully, but the first XEX link exposed unresolved libretro-common frontend services (`filestream_*`, `rf*`, `fill_pathname_join`, `strlcpy/strlcat`). Upstream's `STATIC_LINKING=1` branch intentionally excludes these implementations because a normal libretro host provides them.

- Added a reproducible, idempotent patch script for the pinned upstream `libretro/Makefile.common`.
- It removes only the outer `STATIC_LINKING` source exclusion and retains the nested UWP/CD-ROM guards.
- It therefore compiles the upstream file stream, VFS, path and compatibility helpers into the static Xenon archive; no empty symbol stubs are added.
- Host regression test verifies that nested guards remain and applying the patch twice is safe.
- The XEX workflow applies the patch immediately before building the pinned core.

**Status:** source/build correction committed; next CI must prove all helpers compile and the final XEX links. Core runtime callbacks and actual ROM execution remain separate tasks.


## 23. Xenon VFS platform define — 15 December 2026

The first static IO helper build stopped because upstream `memmap.h` included `sys/mman.h`, which is not provided by the XSDK/newlib Xenon toolchain. The same upstream header already contains an explicit no-mman branch for `_XBOX`; the Xenon make target defined `__LIBXENON__` but not `_XBOX`.

- Added the upstream Xbox platform define `-D_XBOX` to the Xenon core build flags.
- This selects the existing `No mman available` branch and disables the optional mmap fast path; normal file IO still uses the upstream VFS/filestream sources.
- No emulation source files were modified.

**Status:** platform flag correction committed; the next XEX CI must verify helper compilation, archive creation and final link.


## 24. Correct Xenon no-mmap selection without legacy Xbox macro — 15 December 2026

The `_XBOX` macro avoided `sys/mman.h` but also selected a legacy Xbox 360 XDK path in upstream UTF encoding code, which requires unavailable `xtl.h`.

- Removed `-D_XBOX` from the XSDK compiler flags; kept `-D__LIBXENON__` provided by the official Xenon target.
- Extended the reproducible upstream patch script to add `__LIBXENON__` to the existing no-mman condition in `libretro-common/include/memmap.h`.
- The generic VFS path now skips optional mmap without pretending to be the legacy XDK platform.
- Host regression test verifies the Xenon branch and idempotence.

**Status:** corrected source preparation committed. The next CI checks whether the remaining common IO sources compile and whether the final core archive links.


## 25. Первый Libretro host adapter — 15 декабря 2026

Добавлен самостоятельный Xbox 360 frontend adapter поверх статически связанного Genesis Plus GX:

- Зарегистрированы environment/video/audio/input callbacks и вызовы core lifecycle `retro_init`, `retro_load_game`, `retro_run`, `retro_reset`, `retro_unload_game`, `retro_deinit`.
- Реализован environment contract: system/save directories, RGB565/0RGB1555, audio/video enable, input bitmask, logging, geometry и AV info; внешний VFS корректно отклоняется, чтобы upstream использовал включённый libretro-common fallback.
- Видео callback обновляет Xenos `XsdkTexture` (RGB565/0RGB1555) из кадров ядра.
- Ввод Xbox gamepad преобразуется в Libretro joypad IDs; L3+R3 открывает overlay.
- Stereo audio batch ресемплируется с 44.1 kHz к XSDK 48 kHz и подаётся в XSDK audio frames (6-channel planar layout).
- Добавлены файловые операции SRAM и 10 state slots: CRC32 filenames, ограничение размера, temp write + flush + rename, проверка полного размера перед unserialize.
- В главном меню A теперь пытается загрузить фактический ROM; game view показывает Xenos frame texture, а overlay имеет Resume/Reset/Save/Load/SRAM/Return to Library.

### Проверка и ограничения

- Код добавлен в XEX target; run `49612335773` проходит build pipeline и ещё выполняется на момент записи.
- Ни успешная компиляция, ни статическая линковка не доказывают корректность аудио-тайминга, аппаратного видеовывода, SRAM и save states.
- Внутренняя проверка на реальной Xbox 360 FREEBOOT/RGH остаётся обязательной.
- Нет пока проверенного подтверждения запуска реального ROM; отмечать это как готовое нельзя до CI PASS и console smoke test.


## 26. Generated clean cosmic/Earth background — 16 December 2026

A separate background generator now creates the approved composition style without baking any menu UI into the texture.

- Added `tools/generate_genesis_pro_background.py`: deterministic deep-space star field, Earth with atmospheric rim, and a 16-bit console/controller silhouette.
- Outputs `assets/background/menu_background_1280x720.png` for preview and opaque `menu_background.dds` in DXT1/BC1 for the Xbox 360 background loader.
- The full Library screenshot remains a design reference only; labels, panels, cover art, metadata and controller hints remain dynamic ImGui content.
- Added a mandatory XEX workflow step to generate both files before CMake configuration, then verify both are copied beside the XEX.
- Added host tests for 16:9 image output, scene variation, DDS header, DXT1 FourCC and payload size.
- Local test source on HOME-PC was clean before switching from the roadmap base to `feature/genesis-pro-runtime-settings-20261216`; the previous package-root XEX and save directories were not modified.

### Verification

- Host CI run `49680959587`: **SUCCESS**. CMake host tests, DDS preparation tests, generated-background tests, UI asset tests, static-core IO patch tests and XSDK sampler patch tests all passed.
- Menu CI run `49680959586`: **SUCCESS**.
- XEX build run `49680959585`: launched for the updated PR head; final native build and asset packaging must pass before publishing a replacement XEX.
- Physical Xbox 360 Xenos background appearance, color quality, and frame-time remain unverified. No Xenia run is used as hardware acceptance.


## 27. XEX package with generated background — 16 December 2026

GitHub Actions XEX run `49681258375` (#40) completed with **SUCCESS** on head `ceb0c418c2fdd4ad9006b5690e1b4805a844b929`.

- Static Genesis Plus GX Xenon core build: passed.
- XSDK runtime and shader compiler: passed.
- Clean background generation: passed.
- XEX link/package: passed.
- Runtime asset verification: passed.
- GitHub artifact upload: passed.

Artifact: `genesis-pro-xbox360-package`, 22,983,745 bytes, artifact SHA-256 `edb3b7b8942840588dc191dede33dda49dfa9ee05d472a6d34dec1f0ec2273fc`.
Extracted `genesis_pro.xex`: 7,860,224 bytes, SHA-256 `89f8cfae7c9b14a92f4236d7b99ccb7a5935be1aba1a8b2c5162a643beba1265`.
DDS: 1280x720, DXT1/BC1, 460,928 bytes; header and computed block payload length match exactly.
PNG preview: `assets/background/menu_background_1280x720.png`.

The ZIP was independently checked with `testzip()`; all 848 entries passed archive integrity.

### Spiral-galaxy artwork refinement

After inspecting the first PNG preview, added a four-arm spiral-galaxy layer to the separate background generator and documented the new composition. The newer head is `48ab2de2d4f0a21d75f91769d6ffeca487f4ffd2`.

- Host tests #41: **SUCCESS**.
- Menu tests #26: **SUCCESS**.
- XEX build #42: launched; its package must replace run #40 only after link, asset verification and artifact upload all pass.

Physical Xbox 360 rendering, color quality, memory use, frame-time and actual ROM execution remain unverified. Xenia is not used as hardware acceptance.
