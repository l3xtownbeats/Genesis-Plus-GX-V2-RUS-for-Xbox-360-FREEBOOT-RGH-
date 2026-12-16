# GENESIS PRO — рабочий список задач

**Дата фиксации:** 15 декабря 2026  
**Ветка:** `feature/genesis-pro-roadmap-20261215`  
**Статус:** требования владельца зафиксированы; выполнение задач не подразумевается самим фактом записи.

Этот список дополняет `GENESIS_PRO_ROADMAP.md`. Исходную сборку Genesis Plus GX V2 не перезаписывать: GENESIS PRO разрабатывать отдельно.

## 1. Фон главного меню

- [ ] Найти предоставленное владельцем космическое изображение и проверить фактическую структуру папок/форматов в архиве образца.
- [ ] Подготовить исходный PNG с правильным соотношением сторон 16:9.
- [ ] Сделать вариант 1280×720 как базовый для X360.
- [ ] Отдельно подготовить 1920×1080 только после проверки реального видеорежима, памяти и пропускной способности Xenos.
- [ ] Сохранить мастер-изображение и производные assets в отдельном каталоге GENESIS PRO; не изменять оригинал.
- [ ] Выбрать формат загрузки текстуры, подтверждённый Xenos renderer. PNG допустим как asset-источник; DDS не считать автоматически поддерживаемым: проверить декодирование/формат GPU upload.
- [ ] Реализовать фон под UI, затемнение/лёгкий blur и полупрозрачные стеклянные панели.
- [ ] Проверить кадрирование на фактическом телевизионном режиме и безопасной области экрана.

**Приёмка:** фон отображается без растяжения и заметных артефактов в главном меню на реальной консоли; UI читаем поверх изображения.

## 2. Видео, масштабирование и шейдеры

- [ ] Сначала реализовать nearest/point sampling.
- [ ] Реализовать integer scaling с сохранением исходного aspect ratio, letterbox/pillarbox и настройкой overscan.
- [ ] Добавить отдельный переключаемый bilinear режим.
- [ ] Добавить лёгкие scanlines и бюджетный CRT preset под Xenos.
- [ ] Изучить возможность адаптации CRT-Royale, xBR/xBRZ и HQx; оценить CPU/GPU time, память и качество после портирования.
- [ ] Добавлять сложные фильтры только после успешной компиляции под целевой backend и измерения на Xbox 360.
- [ ] Сохранять shader preset и scaling settings в конфигурации.
- [ ] Проверить frame pacing, отсутствие tearing/stalls и стабильность после длительной сессии.

**Техническое уточнение:** Genesis Plus GX — ядро эмуляции. Наличие CRT-Royale, xBR/HQx зависит от графического frontend/shader pipeline и конкретного порта; нельзя считать, что эти фильтры уже встроены в core или автоматически работают на Xenos. Под «4K-качеством» понимается максимально чёткая картинка, integer scaling и подходящий CRT-эффект в реально доступном разрешении. Настоящий 3840×2160 рендер не является целью для Xbox 360.

**Приёмка:** базовый nearest/integer режим надёжно работает; каждый дополнительный preset включается отдельно и прошёл измерения производительности на консоли.

## 3. Библиотека игр и навигация

- [ ] Провести аудит встроенного файлового браузера текущей Genesis Plus GX V2 (RetroArch-based package): определить его фактические возможности, skin assets, thumbnails/covers и настройки.
- [ ] Не считать существующий браузер готовым GENESIS PRO UI: решить, какие компоненты можно безопасно переиспользовать, а какие необходимо реализовать в отдельном frontend.
- [ ] Реализовать библиотеку, которая открывается сразу после запуска GENESIS PRO.
- [ ] Сделать рекурсивный сканер ROM-каталогов с проверкой обычных файлов, регистра расширений, вложенных папок и исключением служебных каталогов.
- [ ] Поддержать форматы только тех систем и архивов, которые реально обслуживает собранное ядро.
- [ ] Добавить обложки из локального cache/covers и placeholder для отсутствующих изображений.
- [ ] Добавить metadata/CRC lookup; неизвестные значения показывать как Unknown, не выдумывать год, ревизию и регион.
- [ ] Реализовать выбор стиком вверх/вниз и D-pad, A — запуск/подтверждение, B — назад.
- [ ] Реализовать LB/RB для фильтра/категорий, сортировку и избранное.
- [ ] Добавить плавную прокрутку, deadzone и задержку автоповтора, чтобы удержание стика не перескакивало через всю библиотеку.

**Приёмка:** список корректно показывает ROM-файлы из вложенных каталогов, не выводит служебные файлы, стабильно управляется геймпадом и запускает только те форматы, которые поддерживаются выбранным core.

## 4. Игровой overlay и управление

- [ ] Реализовать единый input mapping для Xbox 360 Controller.
- [ ] Назначить L3+R3 на открытие/закрытие внутриигрового overlay.
- [ ] Сделать детект комбинации по фронту перехода «комбинация не нажата → комбинация нажата», а не проверять независимые фронты L3 и R3: кнопки могут нажиматься не в один кадр.
- [ ] Добавить в overlay Resume, Reset, Save State, Load State, SRAM, Video, Audio, Controls, Core Options и Return to Library.
- [ ] Назначить START на быстрое сохранение в выбранный слот и отображать подтверждение/ошибку.
- [ ] Сохранить управление работоспособным после открытия и закрытия overlay.

**Приёмка:** все команды доступны геймпадом; L3+R3 не срабатывает повторно при удержании; сохранения переживают перезапуск приложения.

## 5. Эмуляционное ядро, звук и совместимость

- [ ] Подключить Genesis Plus GX как фактическое ядро, а не оставлять заглушку загрузки ROM.
- [ ] Проверить Mega Drive/Genesis, Master System, Game Gear и SG-1000 на реальных тестовых образах.
- [ ] Отдельно реализовать и проверить Sega/Mega CD при наличии требуемого BIOS и поддерживаемых образов.
- [ ] Отдельно оценить PicoDrive для 32X; не заявлять 32X поддерживаемым до успешного порта и теста.
- [ ] Подключить видеокадры core к Xenos renderer.
- [ ] Подключить PCM ring buffer и подтверждённый xsdk audio backend; стабилизировать синхронизацию A/V.
- [ ] Проверить режимы YM2612/OPN2 и SN76489 только в пределах реальных настроек ядра.
- [ ] Проверить SRAM и serialize/unserialize save states.
- [ ] Проверить работу на реальной Xbox 360 FREEBOOT/RGH.

**Приёмка:** запускаются проверенные тестовые игры каждой заявленной системы; есть изображение, звук, ввод и рабочие сохранения. Непроверенные ревизии/системы не маркировать как полностью совместимые.

## 6. Подготовка, сборка и упаковка

- [ ] Завершить аудит текущей V2 и сохранить резервную копию.
- [ ] Проверить xsdk toolchain и imgui-xenon backend для целевой консоли.
- [ ] Создать отдельную структуру GENESIS PRO, не смешивая её с исходным package.
- [ ] Сохранить upstream Genesis Plus GX source, полный LICENSE.txt и third-party notices.
- [ ] Сделать минимальный XEX proof-of-concept: старт, инициализация SDK, ImGui-XSDK, ввод контроллера, лог и корректное завершение.
- [ ] Собрать воспроизводимый XEX с конфигом, assets, shaders, covers/cache и каталогами пользовательских ROM/BIOS.
- [ ] Провести smoke tests, длительный запуск, проверку чтения USB/HDD и возврата в dashboard.
- [ ] Подготовить README, известные ограничения и release checklist.

## 7. Важные исправления к присланному desktop-каркасу

Пример с GLFW + Vulkan 1.3 + `imgui_impl_glfw`/`imgui_impl_vulkan` — только возможный desktop-preview, не Xbox 360 XEX. Для консольной цели применять xsdk/Xenos и совместимый `imgui_impl_xsdk`.

Представленный фрагмент `main.cpp` не является готовой рабочей программой: Vulkan instance/device/surface/swapchain/render pass не инициализированы; `LaunchGame()` оставляет TODO вместо загрузки core; сканер не рекурсивен, не фильтрует директории и зависит от регистра расширения; ZIP не запускается без соответствующего архивного backend; обработку L3+R3 нужно исправить на состояние всей комбинации. Следовательно, код использовать как описание UX/прототипа, но не считать готовым frontend или доказательством работающего запуска игры.

## 8. Рекомендуемая очередность

1. Stage 0: аудит, резервная копия, проверка SDK и структуры V2.
2. Stage 1: ROM scanner, библиотека, metadata и host-side tests.
3. Stage 2: Genesis Plus GX adapter и первый XEX/первый кадр.
4. Stage 3: Xenos nearest/integer renderer и фон.
5. Stage 4: звук, ввод, SRAM/save states.
6. Stage 5: главное стеклянное меню и навигация.
7. Stage 6: игровой overlay, настройки и анимации.
8. Stage 7: лёгкий CRT/scanline и оптимизация.
9. Stage 8: проверка на реальной консоли и упаковка релиза.

**Глобальное правило:** сначала обеспечить рабочий запуск игры, корректный кадр, управление, звук и сохранения. Затем добавлять визуальные эффекты. Исходную V2 сборку сохранять нетронутой до прохождения критериев приёмки GENESIS PRO.


## 9. Воспроизвести утверждённый макет меню GENESIS PRO

**Визуальный эталон:** Library-файл «Космическая библиотека Genesis Plus GX.png» (libfile_15f44af152b4819194ffc9d8e3336b36). Он содержит полный макет интерфейса и используется для визуальной сверки, а не как текстура фона.

- [ ] Завести неизменённую копию эталонного PNG в assets/reference/menu_mockup_approved.png.
- [ ] Подготовить отдельную чистую космическую фоновую сцену без встроенных панелей/надписей; полный эталонный screenshot не использовать как background texture.
- [ ] Повторить верхнюю шапку: GENESIS PLUS GX слева, логотипы SEGA и XBOX 360 справа.
- [ ] Повторить левую панель «БИБЛИОТЕКА ИГР»: категории ВСЕ / MD / SMS / GG / SG-1000 и список игр; выбранная строка — cyan glow + золотой ▶.
- [ ] Повторить правую панель «СЕЙЧАС ВЫБРАНО»: обложка/превью, имя, система, регион, ревизия, CRC32 и статус запуска.
- [ ] В правой панели отобразить «БЫСТРЫЕ НАСТРОЙКИ»: видеорежим, масштабирование, доступный режим YM2612/OPN2, регион.
- [ ] Повторить нижнюю панель подсказок: A запуск, B назад, LS навигация, L3+R3 меню в игре, LB/RB фильтр.
- [ ] Сохранить стиль: темно-синие стеклянные панели, скруглённые углы, тонкая голубая обводка, cyan заголовки, белый текст, золотой selection marker, зелёный статус.
- [ ] Использовать динамическую геометрию, а не абсолютную раскладку на фиксированный экран 1920×1080; учитывать safe area/overscan и текущий viewport.
- [ ] Реальные значения ROM count, CRC, регион, ревизию, активный фильтр и готовность запуска получать из реальных модулей. Демонстрационные значения макета не копировать в runtime.
- [ ] Проверить совпадение структуры и компоновки с эталоном на снимке XEX с реальной Xbox 360.

**Приёмка:** меню повторяет композицию утверждённого изображения; все элементы динамические, управляются геймпадом и работают в XEX. Наличие одного статичного скриншота или desktop-preview не закрывает задачу.


## 10. Render layer главного меню — 15 декабря 2026

- [x] Добавлен backend-neutral C draw contract в \`src/menu/library_menu_render.h\`: прямоугольники, текст, изображения.
- [x] Добавлена логика отрисовки композиции утверждённого меню в \`src/menu/library_menu_render.c\`.
- [x] Добавлены fake-renderer tests в \`tests/library_menu_render_test.c\`.
- [x] Добавлен GitHub Actions workflow \`.github/workflows/genesis-pro-menu-tests.yml\` с host compile и запуском тестов.
- [x] Проверить результат CI: run 49580220907 успешно скомпилировал и запустил оба host test binaries.
- [ ] Подключить callbacks к Xenos/XDK и imgui-xenon; не использовать Vulkan/GLFW в XEX.
- [ ] Подготовить отдельный чистый background asset; утверждённый full-menu PNG хранить только как reference.
- [ ] Интегрировать меню в XEX и выполнить тест на реальной Xbox 360 FREEBOOT/RGH.

**Важно:** четыре отмеченных пункта означают наличие исходников/настроенных проверок в репозитории, но не подтверждают компиляцию, Xenos-рендеринг или готовность XEX.


## 10. Render layer главного меню — 15 декабря 2026

- [x] Добавлен backend-neutral C draw contract в \`src/menu/library_menu_render.h\`: прямоугольники, текст, изображения.
- [x] Добавлена логика отрисовки композиции утверждённого меню в \`src/menu/library_menu_render.c\`.
- [x] Добавлены fake-renderer tests в \`tests/library_menu_render_test.c\`.
- [x] Добавлен GitHub Actions workflow \`.github/workflows/genesis-pro-menu-tests.yml\` с host compile и запуском тестов.
- [ ] Проверить результат CI и устранить все предупреждения/ошибки.
- [ ] Подключить callbacks к Xenos/XDK и imgui-xenon; не использовать Vulkan/GLFW в XEX.
- [ ] Подготовить отдельный чистый background asset; утверждённый full-menu PNG хранить только как reference.
- [ ] Интегрировать меню в XEX и выполнить тест на реальной Xbox 360 FREEBOOT/RGH.

**Важно:** четыре отмеченных пункта означают наличие исходников/настроенных проверок в репозитории, но не подтверждают компиляцию, Xenos-рендеринг или готовность XEX.


## 11. Аудит существующего Xbox 360 runtime-пакета — 15 декабря 2026

Проверена папка C:\Users\L3XTOWN\Desktop\Genesis Plus GX V2 RUS XBOX360 в режиме read-only.

- [x] Установлено, что папка содержит runtime-пакет с default.xex, а не Git checkout исходников.
- [x] Инвентаризированы основные каталоги media, roms, system, savefiles, savestates.
- [x] Подтверждены бинарная XUI/XUR сцена и отдельные HD/SD UI scenes.
- [x] Найдены уже присутствующие Cg/CgP шейдеры: nearest, bilinear, scanline, xBR, HQx и CRT-Royale resources.
- [ ] Проверить наличие Xbox UI Tool/XUI compiler и исходников XUI на HOME-PC.
- [ ] Сопоставить имеющиеся XUR scene names/IDs с возможностями runtime; не менять бинарные XUR наугад.
- [ ] Сохранить архивную копию перед любыми изменениями установленного пакета.
- [ ] Выбрать подтверждённый backend для нового меню: XUI skin для существующего runtime либо отдельный XEX на xsdk/Xenos/imgui-xenon.

**Никакие файлы установленной V2 не изменялись.** Наличие Cg/CgP shaders в пакете не означает поддержку GLSL/SPIR-V; shader pipeline должен соответствовать текущему XEX/backend.


## 15. Approved screenshot as the fixed UI baseline

- [x] Lock the left/right panel proportions to the approved 16:9 composition.
- [x] Widen the left library panel and selected-game details card.
- [x] Enlarge the game cover preview and preserve title + system/region/revision/CRC metadata rows.
- [x] Use translucent glass fills, cyan outlines and a gold selected-row pointer.
- [x] Show system tags (MD/SMS/GG/SG-1000) for each ROM entry.
- [x] Add colored A/B button badges and LS/L3/R3/LB/RB keycaps in the bottom bar.
- [x] Remove diagnostic prose from the visual settings area.
- [x] Extend host layout tests to assert panel widths, separation and cover containment.
- [x] Host test workflows on commit 377fe66: menu tests SUCCESS; host tests SUCCESS.
- [ ] Finish the XEX build and inspect the result on actual 1280x720 Xenos output.
- [ ] Supply a Cyrillic font asset with a verified license and verify every Russian string on console.
- [ ] Bind settings controls to working core/video/audio modules; do not display fake READY state.


## 16. Интеграция high-quality UI reference PNG — 15 декабря 2026

- [x] Проверить PNG `GENESIS_PRO_library_max_quality.png`: 1672×941, RGB, 1,804,568 байт; SHA-256 записан в implementation log.
- [x] Зафиксировать назначение файла: эталон полного UI, не background texture.
- [ ] Добавить бинарный PNG в `assets/reference/menu_mockup_approved.png` и проверить совпадение SHA-256.
- [ ] Привести геометрию левой/правой панелей и нижней полосы к новому изображению через safe-area canvas; сохранить открытый центральный промежуток.
- [ ] Сверить размеры cover, title, metadata, quick settings и launch status с новой композицией.
- [ ] Сделать отдельный screenshot/preview реального Xenos-rendered меню и сравнить с эталоном.
- [ ] Проверить русскую типографику и заменить текстовые заглушки SEGA/XBOX 360 на легальные/подтверждённые графические assets.
- [ ] Оставить все демонстрационные данные эталонного изображения вне runtime.


## 17. Modular UI asset pack — 15 December 2026

- [x] Generate transparent glass panel and cover-frame PNGs.
- [x] Generate active selection row and active/idle category tabs.
- [x] Generate A/B/X/Y badges and LS/RS/LB/RB/L3/R3/START/BACK keycaps.
- [x] Generate menu icons and ready/warning/unknown/error indicators.
- [x] Include approved screenshot reference, README and per-file SHA-256 manifest in the local ZIP.
- [x] Visually inspect the assembled preview sheet.
- [ ] Import modular PNGs into `assets/ui/` in the project repository; keep the full mockup in `assets/reference/`.
- [ ] Add/verify Xenos/XSDK PNG texture loader, alpha blending and texture lifetime handling.
- [ ] Wire UI assets into ImGui-XSDK renderer without hardcoding dynamic text or ROM metadata into images.
- [ ] Verify package copy beside the standalone XEX and smoke-test assets on actual Xbox 360 hardware.

**Current truth:** generated local asset pack exists; repository/runtime integration and console validation remain pending.


## 18. Исправление CI и повторный XEX build — 15 декабря 2026

- [x] Исправить лишний обратный слеш в CMake configure command.
- [x] Добавить воспроизводимую генерацию 36 прозрачных PNG assets в XEX pipeline.
- [x] Проверять наличие XEX, UI manifest и всех 36 PNG перед упаковкой.
- [x] Упаковывать runtime assets рядом с XEX в единый artifact.
- [x] Запускать тест генератора PNG в host CI.
- [x] Host CI run 49605204945 — SUCCESS, включая DDS и UI asset generation tests.
- [ ] Завершить link/package XEX в run 49605185045.
- [ ] Проверить структуру/размер XEX и состав package artifact.
- [ ] Исправлять linker/runtime build errors до устойчивого успешного XEX build.
- [ ] Подтвердить старт XEX на реальной Xbox 360 FREEBOOT/RGH.
- [ ] Подключить статическое Genesis Plus GX core; game_active больше не должен быть заглушкой.
- [ ] Реализовать и проверить ROM launch, game video/audio, controller input, SRAM и save states.
- [ ] Подтвердить shader pipeline на Xenos и измерить производительность.

**Не закрывать release checklist до выполнения фактических console acceptance tests.**


## 19. Первый успешный XEX build — 15 декабря 2026

- [x] Получить успешный PowerPC XSDK compile/link/package.
- [x] Проверить XEX на наличие и ненулевой размер.
- [x] Проверить manifest и наличие 36 PNG assets в package.
- [x] Загрузить GitHub artifact package ID 16910248336.
- [ ] Подключить Genesis Plus GX core как статическую библиотеку и заменить launch stub.
- [ ] Реализовать Libretro callbacks: environment, video, audio, input и game lifecycle.
- [ ] Реализовать реальную загрузку ROM и запуск на Mega Drive / Master System / Game Gear / SG-1000.
- [ ] Подключить SRAM, serialize/unserialize и 10 слотов save states.
- [ ] Подключить Xenos texture loader для UI PNG assets или скомпилированного texture pack.
- [x] Добавить автоматическую генерацию чистого 1280x720 PNG + DXT1/BC1 DDS-фона и проверку его упаковки в XEX CI.
- [ ] Подтвердить фактический вид фона и качество текстуры на реальной Xbox 360 Xenos.
- [ ] Привязать лёгкий CRT shader к игровому render pass; измерить время кадра.
- [ ] Оптимизировать и измерить HQx/xBR/CRT-Royale/Mega Bezel; не включать несовместимые shader в release.
- [ ] Протестировать запуск, длительную сессию, возврат в dashboard и файловые операции на реальной Xbox 360 FREEBOOT/RGH.

**Статус:** первая XEX-сборка успешна; полный эмулятор и аппаратная приёмка остаются открытыми.


## 20. Статическая интеграция Genesis Plus GX

- [x] Закрепить upstream Genesis Plus GX source на точной commit revision `51348f65738b0c75f4b8b4488fbc67645e3769af`.
- [x] Сохранить полный upstream LICENSE.txt и bundled component notices.
- [x] Использовать официальный Xenon static archive target `genesis_plus_gx_libretro_xenon360.a`.
- [x] Добавить C++ link-check shim для символа `retro_api_version()`.
- [x] Добавить сборку статического ядра в XEX CI и импорт архива в CMake.
- [x] Включить полный pinned core source tree в XEX package.
- [ ] Подтвердить успешную сборку static archive и финальную XEX link после интеграции.
- [ ] Реализовать core lifecycle: callbacks, retro_init/deinit, retro_load_game/unload, retro_run.
- [ ] Реализовать video callback и Xenos frame upload/texture format conversion.
- [ ] Реализовать audio batch callback и XSDK audio ring buffer/output.
- [ ] Привязать XInput polling/state к libretro joypad API и нужным контроллерам.
- [ ] Реализовать SRAM get_memory_data/size и persistent storage.
- [ ] Реализовать serialize/unserialize и 10 save state slots с atomic file writes.
- [ ] Реализовать in-game overlay L3+R3 и реальные команды Resume/Reset/Save/Load.
- [ ] Провести тест запуска ROM на настоящей Xbox 360 FREEBOOT/RGH и измерить скорость/стабильность.

**Лицензия:** upstream Genesis Plus GX запрещает продажу и коммерческое использование. Не публиковать коммерческую сборку с этим ядром.


## 21. Fix Genesis Plus GX build command

- [x] Fix doubled shell continuation backslashes in the static core Make invocation.
- [ ] Confirm the compiler starts and builds `genesis_plus_gx_libretro_xenon360.a`.
- [ ] Resolve any actual source/compiler errors if reported.
- [ ] Confirm core archive is linked into `genesis_pro.xex` and packaged with the pinned source tree.


## 22. Static core frontend IO support

- [x] Identify unresolved file/VFS/path symbols from actual XEX linker output.
- [x] Confirm upstream Xenon static target excludes libretro-common host IO helpers.
- [x] Add idempotent patch for upstream Makefile.common that re-enables official helper sources.
- [x] Preserve nested UWP and CD-ROM conditional sections.
- [x] Add host regression test for patch behavior and idempotence.
- [x] Add patch invocation to the pinned-core build workflow.
- [ ] Confirm helper source compilation under PowerPC XSDK.
- [ ] Confirm final XEX link succeeds with no unresolved symbols.
- [ ] Implement actual Libretro callback host and ROM lifecycle.


## 23. Xenon VFS compile compatibility

- [x] Trace `sys/mman.h` failure to upstream memmap platform detection.
- [x] Use existing upstream `_XBOX` no-mman branch for Xenon build.
- [ ] Confirm VFS/filestream helper compilation completes under XSDK.
- [ ] Confirm XEX link resolves all libretro-common IO symbols.
- [ ] Confirm file loading and SRAM/state persistence on actual hardware.


## 24. Xenon mmap compatibility correction

- [x] Remove legacy `_XBOX` macro that incorrectly selects old XDK `xtl.h` code.
- [x] Patch upstream memmap platform condition to recognize `__LIBXENON__` directly.
- [x] Extend host regression test for Xenon no-mmap branch and patch idempotence.
- [ ] Confirm static core helper sources compile with XSDK.
- [ ] Confirm XEX link succeeds with static Genesis Plus GX archive.


## 25. Libretro runtime host и запуск игр

- [x] Создать Xbox host adapter с environment/video/audio/input callback registration.
- [x] Добавить core lifecycle calls: init/load/run/reset/unload/deinit.
- [x] Передавать ROM path и CRC32 из library selection в `retro_load_game`.
- [x] Создать Xenos texture для кадров ядра и отображать game frame в frontend.
- [x] Передавать D-pad/face/shoulder/trigger/thumb-click input в joypad API.
- [x] Добавить resampling 44.1→48 kHz и XSDK audio frame queue.
- [x] Добавить SRAM persistence и 10 serialize/unserialize slots с atomic temp-file write.
- [x] Подключить игровые команды overlay: Resume/Reset/Save/Load/Save SRAM/Return.
- [ ] Успешно скомпилировать и связать host adapter в XEX CI.
- [ ] Исправить ошибки компиляции/линковки и host tests по результатам CI.
- [ ] Проверить фактическую загрузку ROM, кадровый вывод, ввод и звук.
- [ ] Проверить SRAM и все 10 слотов на перезапуск приложения.
- [ ] Проверить L3+R3 overlay на геймпаде.
- [ ] Провести smoke test на реальной Xbox 360 FREEBOOT/RGH.

**Текущий статус:** реализация host adapter закоммичена; CI run 49612335773 выполняется. Ни один hardware acceptance пункт пока не закрыт.


## 26. Clean cosmic main-menu background

- [x] Generate a separate space/Earth/console/controller illustration without embedded UI.
- [x] Produce a 1280x720 preview PNG and opaque DXT1/BC1 DDS.
- [x] Add automated host tests for image aspect/variation and DDS structure.
- [x] Generate assets in the Xbox 360 XEX workflow and verify that both files are packaged beside the XEX.
- [x] Inspect generated PNG preview; add a spiral-galaxy layer after the first visual review.
- [ ] Confirm DDS rendering, color quality and memory/frame impact on real Xbox 360 hardware.


## 27. Verified background XEX package

- [x] Complete XEX build #40 with background generator enabled.
- [x] Verify both background files are present beside the XEX.
- [x] Validate the 1280x720 DXT1 DDS header and exact payload size.
- [x] Validate ZIP integrity and calculate XEX / artifact SHA-256.
- [x] Add spiral-galaxy artwork refinement.
- [x] Pass host tests #41 and menu tests #26 on the refined artwork head.
- [ ] Complete XEX build #42 and verify the refined background package.
- [ ] Confirm DDS appearance, color quality and memory/frame impact on real Xbox 360 hardware.


## 28. Remaining settings and library acceptance — 16 December 2026

This checklist distinguishes implemented runtime functions from requested functions that must not be presented as working yet.

- [x] Video sampler: Nearest and Bilinear are connected to the XSDK sampler callbacks.
- [x] Game viewport: Original 4:3, Integer, Fit and Stretch sizing plus aspect and overscan controls are applied in the game view.
- [x] Audio: game-volume control and mute are connected to the XSDK PCM path.
- [x] Core options: actual Genesis Plus GX options are exposed through the in-game Core Options page, including the registered region and YM2612 options.
- [x] Controls: player 1/2 button remapping is persisted in the frontend config.
- [x] Saves: ten state slots and explicit SRAM save are exposed by the overlay.
- [x] Library: ROM categories and rescan are implemented.
- [ ] Speed: implement and test 100%, Turbo and Slow Motion against core timing and audio queue behaviour.
- [ ] Music: integrate an actual menu music asset/source, mixer, lifecycle and mute/volume control.
- [ ] UI sounds: integrate a real sound bank and test focus/accept/back sounds.
- [ ] CRT / Scanlines: implement Xenos-compatible runtime passes, expose only compiled/validated presets and measure frame cost on hardware.
- [ ] Shader preset management: enumerate only presets with a compatible Xenos pass; do not expose unsupported PC shader files as working choices.
- [ ] Library: implement favourite toggle/persistence; the scanner currently initializes every ROM's `favorite` flag to false.
- [ ] Library: implement sorting controls (title/system) and preserve current selection across sort/rescan.
- [ ] Saves: confirm SRAM autosave timing on unload/exit and verify all ten save-state slots across app restart.
- [ ] Full settings UX: expose a dedicated library-accessible settings entry, not only the in-game L3+R3 overlay.
- [ ] Xbox 360: run video/audio/input/save/menu acceptance on real FREEBOOT/RGH hardware.

No speed, music, UI-sound, CRT or scanline switch should be displayed as available until the corresponding runtime path exists. Current successful CI is build/host evidence only, not hardware acceptance.
