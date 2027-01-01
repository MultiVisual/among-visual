<div align="center">

<img src="assets/logo.png" alt="Логотип Among Visual" width="140" />

# Among Visual

**Клиентский визуальный мод для Among Us — меню Liquid Glass, косметика, зимняя и космическая атмосфера, синхронизация образов между игроками и ноль правок файлов игры.**

[![English](https://img.shields.io/badge/lang-English-1E1F26?style=flat-square)](README.md)
[![Українська](https://img.shields.io/badge/lang-%D0%A3%D0%BA%D1%80%D0%B0%D1%97%D0%BD%D1%81%D1%8C%D0%BA%D0%B0-1E1F26?style=flat-square)](README.uk.md)
[![Русский](https://img.shields.io/badge/lang-%D0%A0%D1%83%D1%81%D1%81%D0%BA%D0%B8%D0%B9-FF387C?style=flat-square)](README.ru.md)

<p>
  <a href="https://github.com/MultiVisual/among-visual/releases/latest"><img src="https://img.shields.io/github/v/release/MultiVisual/among-visual?style=for-the-badge&color=FF387C&label=%D0%A0%D0%95%D0%9B%D0%98%D0%97" alt="Последний релиз" /></a>
  <a href="https://github.com/MultiVisual/among-visual/releases"><img src="https://img.shields.io/github/downloads/MultiVisual/among-visual/total?style=for-the-badge&color=FFB03A&label=%D0%A1%D0%9A%D0%90%D0%A7%D0%98%D0%92%D0%90%D0%9D%D0%98%D0%99" alt="Скачивания" /></a>
  <img src="https://img.shields.io/badge/%D0%9B%D0%B8%D1%86%D0%B5%D0%BD%D0%B7%D0%B8%D1%8F-All_Rights_Reserved-1E1F26?style=for-the-badge" alt="Лицензия" />
  <img src="https://img.shields.io/badge/%D0%9F%D0%BB%D0%B0%D1%82%D1%84%D0%BE%D1%80%D0%BC%D0%B0-Windows_10%2F11_(x64)-0078D6?style=for-the-badge&logo=windows&logoColor=white" alt="Windows" />
  <img src="https://img.shields.io/badge/%D0%A1%D1%82%D0%B5%D0%BA-C%2B%2B17_%7C_D3D11_%7C_IL2CPP-00599C?style=for-the-badge&logo=cplusplus&logoColor=white" alt="Стек" />
  <a href="https://discord.gg/PhByFpv6pc"><img src="https://img.shields.io/badge/Discord-%D0%A1%D0%BE%D0%BE%D0%B1%D1%89%D0%B5%D1%81%D1%82%D0%B2%D0%BE-5865F2?style=for-the-badge&logo=discord&logoColor=white" alt="Discord" /></a>
</p>

**[Скачать](#download)** • **[Скриншоты](#showcase)** • **[Возможности](#features)** • **[Быстрый старт](#quick-start)** • **[Сборка](#build)** • **[Архитектура](#architecture)** • **[Сообщество](#community)**

</div>

---

<a id="download"></a>
## ⬇️ Скачать

<div align="center">

<a href="https://github.com/MultiVisual/among-visual/releases/latest">
  <img src="https://img.shields.io/badge/%D0%A1%D0%BA%D0%B0%D1%87%D0%B0%D1%82%D1%8C_%D0%BF%D0%BE%D1%81%D0%BB%D0%B5%D0%B4%D0%BD%D0%B8%D0%B9_%D1%80%D0%B5%D0%BB%D0%B8%D0%B7-AmongVisual.zip_(v1.0)-FF387C?style=for-the-badge&logo=github&logoColor=white" alt="Скачать последний релиз" />
</a>

</div>

<br />

| Файл | Платформа | Требования |
| :--- | :--- | :--- |
| **`AmongVisual.zip`** (`AmongVisual.exe` + `AmongVisual.dll`) | Windows 10 / 11 (x64) | Among Us (Steam, Unity 2022.3.44f1, Direct3D 11, IL2CPP) |

> [!NOTE]
> **Исключительно косметика и честная игра.** Никакого раскрытия ролей/импостеров, волхаков, ESP сквозь стены, показа призраков, спидхака или изменения кулдаунов. **Файлы игры не изменяются** — при закрытии лаунчера или кнопке **Вычистить** всё чисто откатывается.

> [!IMPORTANT]
> Файлы не подписаны сертификатом и подключаются к процессу игры, поэтому Windows SmartScreen или антивирус могут предупреждать. Исходники можно проверить и собрать самостоятельно через Visual Studio C++ Build Tools.

---

<a id="showcase"></a>
## 🖼️ Демонстрация

<div align="center">

<p><img src="docs/menu.png" alt="Вкладка «Образ»" width="820" /><br /><sub>Вкладка «Образ»</sub></p>
<p><img src="docs/cosmetics.png" alt="Косметика на условных персонажах" width="820" /><br /><sub>Косметика на условных персонажах</sub></p>

<table>
<tr>
<td align="center" width="50%"><img src="docs/atmosphere.png" alt="Атмосфера" width="100%" /><br /><sub>Атмосфера</sub></td>
<td align="center" width="50%"><img src="docs/sync.png" alt="Обмен образами с друзьями" width="100%" /><br /><sub>Обмен образами с друзьями</sub></td>
</tr>
<tr>
<td align="center" width="50%"><img src="docs/style.png" alt="Стиль" width="100%" /><br /><sub>Стиль</sub></td>
<td align="center" width="50%"><img src="docs/launcher.png" alt="Лаунчер" width="100%" /><br /><sub>Лаунчер</sub></td>
</tr>
</table>

</div>

---

<a id="features"></a>
## ✨ Ключевые возможности

- **✨ Косметика персонажа** — Нимб, колпак Санты, корона, кошачьи и лисьи уши, рожки; анимированные крылья (ангел / демон / кибер), плащ и ленты; следы, перелив визора, аура, кольцо под ногами и летающий мини-питомец (девять на выбор, среди них тролль-повар, пушистый паучок и тень с фонарём). Это объёмные модели со светом и материалами (мех, вязка, перья, металл), и ящики, стены и темнота закрывают их вместе с персонажем. Рисуются только на персонажах, которых показывает сама игра.
- **🤝 Обмен образами между игроками** — По умолчанию выключен. Друзья с Among Visual в одном онлайн-лобби видят друг у друга образ, цвета, тег, статус из списка и салюты через публичные MQTT-серверы (`broker.emqx.io` / `broker.hivemq.com`, TLS 1.2).
- **🌨️ Космическая и зимняя атмосфера** — Снег на полу карты со следами, которые постепенно тают (в матче надолго остаются только ваши), снегопад, звёзды, лепестки и искры, гирлянды и снежные шапки, пять вайбов (*Зима*, *Закат*, *Кибер*, *Космос*, *Уют*), яркость, контраст, насыщенность, свечение и виньетка. Фильтры не осветляют чёрное в тенях. Зум камеры работает **только в лобби и Freeplay**.
- **🎆 Салюты и фоторежим** — Фейерверк или конфетти по клавише и после победы, чистый кадр без интерфейса, полосы 21:9, копирование кадра в буфер обмена.
- **🪟 Меню Liquid Glass и HUD** — Стеклянное меню `860×640` с шестью вкладками, 15 палитр и свой градиент из двух цветов для каждого украшения, виджеты FPS, часов, таймера лобби и обмена, декоративный прицел.
- **💾 Конфиги и коды образов** — Именованные INI-профили с атомарной записью и коды образа `AMONG-1-...` в одну строку.
- **🧹 Без сторонних библиотек и с чистым откатом** — C++17 на Win32, GDI+, D3D11, HLSL, Schannel и Windows CNG. Всё, что мод меняет в игре, он запоминает и возвращает.

> [!TIP]
> Интерфейс меню и лаунчера — на **русском языке**.

---

<a id="quick-start"></a>
## 🚀 Быстрый старт

1. Скачайте **`AmongVisual.zip`** со страницы [Releases](https://github.com/MultiVisual/among-visual/releases/latest) и распакуйте **`AmongVisual.exe`** и **`AmongVisual.dll`** в одну папку.
2. Запустите **Among Us** через Steam.
3. Откройте **`AmongVisual.exe`** и нажмите **Подключить к игре**.
4. Нажмите **правый Shift** в игре, чтобы открыть меню Liquid Glass.

| Клавиша | Действие |
| :--- | :--- |
| **Правый Shift** (короткое нажатие) | Открыть или закрыть меню |
| **F6** | Фоторежим |
| **F7** | Запустить салют |
| **F8** | Скопировать чистый кадр в буфер обмена |
| **Колесо мыши** | Зум камеры, только в лобби и Freeplay, если он включён |
| **Вычистить** / закрытие лаунчера | Вернуть состояние игры и выгрузить модуль |

Все четыре клавиши меняются в меню. Лаунчер во время игры держите открытым: вместе с ним мод уходит из игры.

<details>
<summary><b>📁 Данные, конфиги, логи и приватность синхронизации</b></summary>

Все настройки, конфиги и лог хранятся в `%AppData%\MultiVisuals\AmongVisual`:

| Путь | Назначение |
| :--- | :--- |
| `AmongVisual.ini` | Текущие настройки (атомарная запись через временный файл) |
| `AmongVisual.log` | Лог работы — смотреть сюда в первую очередь при ошибках |
| `configs\` | Именованные профили |

**Приватность и честная игра (MQTT-синхронизация):**
- **Передаётся:** косметический образ (украшения, цвета, питомец, следы, тег, статус из списка, счётчик салютов) и SHA-256 отпечаток вашего номера в лобби. Адрес канала на сервере получается из SHA-256 хеша кода лобби.
- **Никогда не передаётся:** чат, роли, координаты, ник, логины, email, SteamID, FriendCode и сам код лобби. Как и при любом подключении, сервер видит ваш IP-адрес.
- **Ограничения:** пакеты зашифрованы (AES-256) и подписаны (HMAC-SHA256), но ключ получается из кода лобби, а код короткий. От случайных наблюдателей это защищает; упорный может подобрать код, а каждый, кто его знает, может прочитать или подделать образы в этом лобби. Не пишите в теге личное.
- Чужие образы появляются **только** на игроках, которых сама игра сейчас вам показывает. На скрытых стеной, темнотой, вентиляцией или камуфляжем не рисуется ничего, а живые никогда не видят призраков.

</details>

---

<a id="build"></a>
## 🛠️ Сборка из исходников

Нужен **Visual Studio** (Community или Build Tools) с компонентом разработки на **C++** и Windows SDK.

```bat
:: Сборка AmongVisual.exe и AmongVisual.dll в out\
build.bat

:: Сборка, все тесты и обновление скриншотов в docs\
build.bat test

:: Или по отдельности
out\test.exe engine "C:\Program Files (x86)\Steam\steamapps\common\Among Us"
out\test.exe net
out\test.exe configs .\tmp_shots
out\test.exe overlay .\tmp_shots
out\test.exe menu .\docs
out\launcher_test.exe .\docs

:: По желанию, нужен интернет: два условных клиента через публичные серверы
out\test.exe live
```

---

<a id="architecture"></a>
## 🧠 Архитектура

Меню живёт в отдельном layered-окне, поэтому текст чёткий при любом разрешении. Косметика и HUD рисуются в кадре **Direct3D 11** самой игры. Сетью занимается лаунчер и общается с модулем через общую память (`Local\AmongVisual_net1_<pid>`), внутри игры сокеты не открываются.

Код лежит в `src/`:

| Файлы | Роль |
| :--- | :--- |
| `launcher.cpp`, `net_host.cpp`, `net_crypto.cpp` | Окно лаунчера, подключение и отключение, TLS + MQTT, шифрование |
| `main.cpp` | Вход модуля, клавиши, чистая выгрузка |
| `engine.cpp`, `il2cpp.h`, `scene.h` | Поиск символов IL2CPP по именам, чтение видимой сцены, возврат состояния игры |
| `others.cpp`, `net_link.h` | Игровая сторона обмена, общая память |
| `look.cpp`, `codes.cpp`, `configs.cpp` | Пакет образа, коды `AMONG-1`, настройки и профили |
| `world.cpp` | Украшения на правильной глубине, снег и следы как временные объекты сцены |
| `cosmetics.cpp`, `solid.h`, `texture.cpp`, `paint.h` | 3D-модели и материалы: украшения, следы, питомцы, салюты |
| `overlay.cpp`, `overlay.hlsl`, `filter.hlsl` | Перехват Present, погода, HUD, цветокоррекция |
| `menu.cpp`, `preview.h`, `canvas.h`, `widgets.h`, `theme.h`, `measure.h` | Меню и дизайн-система MultiVisual |
| `skin.cpp` | Семь скинов персонажа: выбор анимации и кадра |
| `test.cpp` | Тесты и скриншоты |

Другие папки: `models/` содержит спрайты скинов, `blender/` — лёгкие модели и скрипт для их рендера, `shared/` — палитры и карту иконок, `docs/` — скриншоты и описание дизайна.

Если обновление игры уберёт какой-то символ, это попадёт в `AmongVisual.log`, а выключится только функция, которой он нужен.

---

<a id="community"></a>
## 🌐 Полезные ссылки

<div align="center">

[![Discord](https://img.shields.io/badge/Discord-Multi_Visual-5865F2?style=for-the-badge&logo=discord&logoColor=white)](https://discord.gg/PhByFpv6pc)
[![Профиль MultiVisual](https://img.shields.io/badge/MultiVisual-%D0%9F%D1%80%D0%BE%D1%84%D0%B8%D0%BB%D1%8C_GitHub-181717?style=for-the-badge&logo=github)](https://github.com/MultiVisual)
[![Changelog](https://img.shields.io/badge/Changelog-%D0%98%D1%81%D1%82%D0%BE%D1%80%D0%B8%D1%8F_%D0%B8%D0%B7%D0%BC%D0%B5%D0%BD%D0%B5%D0%BD%D0%B8%D0%B9-FFB03A?style=for-the-badge&logo=readthedocs&logoColor=111216)](CHANGELOG.md)
[![Сообщить о баге](https://img.shields.io/badge/Issues-%D0%A1%D0%BE%D0%BE%D0%B1%D1%89%D0%B8%D1%82%D1%8C_%D0%BE_%D0%B1%D0%B0%D0%B3%D0%B5-E60039?style=for-the-badge&logo=github)](https://github.com/MultiVisual/among-visual/issues/new)
[![Third-Party](https://img.shields.io/badge/Credits-Third--Party-1E1F26?style=for-the-badge)](THIRD-PARTY.md)

</div>

---

<div align="center">
  <sub>Неофициальный фанатский проект — не связан и не одобрен Innersloth. Иконки: Font Awesome 5 Free Solid (SIL OFL 1.1).</sub>
</div>
