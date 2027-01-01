<div align="center">

<img src="assets/logo.png" alt="Логотип Among Visual" width="140" />

# Among Visual

**Клієнтський візуальний мод для Among Us — меню Liquid Glass, косметика, зимова й космічна атмосфера, синхронізація образів між гравцями та нуль змін файлів гри.**

[![English](https://img.shields.io/badge/lang-English-1E1F26?style=flat-square)](README.md)
[![Українська](https://img.shields.io/badge/lang-%D0%A3%D0%BA%D1%80%D0%B0%D1%97%D0%BD%D1%81%D1%8C%D0%BA%D0%B0-FF387C?style=flat-square)](README.uk.md)
[![Русский](https://img.shields.io/badge/lang-%D0%A0%D1%83%D1%81%D1%81%D0%BA%D0%B8%D0%B9-1E1F26?style=flat-square)](README.ru.md)

<p>
  <a href="https://github.com/MultiVisual/among-visual/releases/latest"><img src="https://img.shields.io/github/v/release/MultiVisual/among-visual?style=for-the-badge&color=FF387C&label=%D0%A0%D0%95%D0%9B%D0%86%D0%97" alt="Останній реліз" /></a>
  <a href="https://github.com/MultiVisual/among-visual/releases"><img src="https://img.shields.io/github/downloads/MultiVisual/among-visual/total?style=for-the-badge&color=FFB03A&label=%D0%97%D0%90%D0%92%D0%90%D0%9D%D0%A2%D0%90%D0%96%D0%95%D0%9D%D0%AC" alt="Завантаження" /></a>
  <img src="https://img.shields.io/badge/%D0%9B%D1%96%D1%86%D0%B5%D0%BD%D0%B7%D1%96%D1%8F-All_Rights_Reserved-1E1F26?style=for-the-badge" alt="Ліцензія" />
  <img src="https://img.shields.io/badge/%D0%9F%D0%BB%D0%B0%D1%82%D1%84%D0%BE%D1%80%D0%BC%D0%B0-Windows_10%2F11_(x64)-0078D6?style=for-the-badge&logo=windows&logoColor=white" alt="Windows" />
  <img src="https://img.shields.io/badge/%D0%A1%D1%82%D0%B5%D0%BA-C%2B%2B17_%7C_D3D11_%7C_IL2CPP-00599C?style=for-the-badge&logo=cplusplus&logoColor=white" alt="Стек" />
  <a href="https://discord.gg/PhByFpv6pc"><img src="https://img.shields.io/badge/Discord-%D0%A1%D0%BF%D1%96%D0%BB%D1%8C%D0%BD%D0%BE%D1%82%D0%B0-5865F2?style=for-the-badge&logo=discord&logoColor=white" alt="Discord" /></a>
</p>

**[Завантажити](#download)** • **[Скріншоти](#showcase)** • **[Можливості](#features)** • **[Швидкий старт](#quick-start)** • **[Збірка](#build)** • **[Архітектура](#architecture)** • **[Спільнота](#community)**

</div>

---

<a id="download"></a>
## ⬇️ Завантаження

<div align="center">

<a href="https://github.com/MultiVisual/among-visual/releases/latest">
  <img src="https://img.shields.io/badge/%D0%97%D0%B0%D0%B2%D0%B0%D0%BD%D1%82%D0%B0%D0%B6%D0%B8%D1%82%D0%B8_%D0%BE%D1%81%D1%82%D0%B0%D0%BD%D0%BD%D1%96%D0%B9_%D1%80%D0%B5%D0%BB%D1%96%D0%B7-AmongVisual.zip_(v1.0)-FF387C?style=for-the-badge&logo=github&logoColor=white" alt="Завантажити останній реліз" />
</a>

</div>

<br />

| Файл | Платформа | Вимоги |
| :--- | :--- | :--- |
| **`AmongVisual.zip`** (`AmongVisual.exe` + `AmongVisual.dll`) | Windows 10 / 11 (x64) | Among Us (Steam, Unity 2022.3.44f1, Direct3D 11, IL2CPP) |

> [!NOTE]
> **Виключно косметика та чесна гра.** Жодного розкриття ролей/імпостерів, волхаків, ESP крізь стіни, показу привидів, спіду чи змін кулдаунів. **Жоден файл гри не змінюється** — при закритті лаунчера або кнопці **Вычистить** усе чисто повертається.

> [!IMPORTANT]
> Файли не мають цифрового підпису й підключаються до процесу гри, тому Windows SmartScreen або антивірус можуть попереджати. Код можна перевірити й зібрати самостійно через Visual Studio C++ Build Tools.

---

<a id="showcase"></a>
## 🖼️ Демонстрація

<div align="center">

<p><img src="docs/menu.png" alt="Вкладка «Образ»" width="820" /><br /><sub>Вкладка «Образ»</sub></p>
<p><img src="docs/cosmetics.png" alt="Косметика на умовних персонажах" width="820" /><br /><sub>Косметика на умовних персонажах</sub></p>

<table>
<tr>
<td align="center" width="50%"><img src="docs/atmosphere.png" alt="Атмосфера" width="100%" /><br /><sub>Атмосфера</sub></td>
<td align="center" width="50%"><img src="docs/sync.png" alt="Обмін образами з друзями" width="100%" /><br /><sub>Обмін образами з друзями</sub></td>
</tr>
<tr>
<td align="center" width="50%"><img src="docs/style.png" alt="Стиль" width="100%" /><br /><sub>Стиль</sub></td>
<td align="center" width="50%"><img src="docs/launcher.png" alt="Лаунчер" width="100%" /><br /><sub>Лаунчер</sub></td>
</tr>
</table>

</div>

---

<a id="features"></a>
## ✨ Ключові можливості

- **✨ Косметика персонажа** — Німб, ковпак Санти, корона, котячі та лисячі вуха, ріжки; анімовані крила (янгол / демон / кібер), плащ і стрічки; сліди, перелив візора, аура, кільце під ногами та літаючий міні-улюбленець (дев’ять на вибір, серед них троль-кухар, пухнастий павучок і тінь із ліхтарем). Це об’ємні моделі зі світлом і матеріалами (хутро, в’язка, пір’я, метал), і ящики, стіни та темрява закривають їх разом із персонажем. Малюються лише на персонажах, яких показує сама гра.
- **🤝 Обмін образами між гравцями** — Типово вимкнений. Друзі з Among Visual в одному онлайн-лобі бачать одне в одного образ, кольори, тег, статус зі списку та салюти через публічні MQTT-сервери (`broker.emqx.io` / `broker.hivemq.com`, TLS 1.2).
- **🌨️ Космічна та зимова атмосфера** — Сніг на підлозі карти зі слідами, що поступово тануть (у матчі надовго лишаються тільки ваші), снігопад, зорі, пелюстки та іскри, гірлянди й снігові шапки, п’ять вайбів (*Зима*, *Захід сонця*, *Кібер*, *Космос*, *Затишок*), яскравість, контраст, насиченість, світіння та віньєтка. Фільтри не висвітлюють чорне в тінях. Зум камери працює **лише в лобі та Freeplay**.
- **🎆 Салюти та фоторежим** — Феєрверк або конфеті за клавішею та після перемоги, чистий кадр без інтерфейсу, смуги 21:9, копіювання кадру в буфер обміну.
- **🪟 Меню Liquid Glass і HUD** — Скляне меню `860×640` із шістьма вкладками, 15 палітр і власний градієнт із двох кольорів для кожної прикраси, віджети FPS, годинника, таймера лобі та обміну, декоративний приціл.
- **💾 Конфіги та коди образів** — Іменовані INI-профілі з атомарним записом і коди образу `AMONG-1-...` в один рядок.
- **🧹 Без сторонніх бібліотек і з чистим відкатом** — C++17 на Win32, GDI+, D3D11, HLSL, Schannel і Windows CNG. Усе, що мод змінює у грі, він запам’ятовує й повертає.

> [!TIP]
> Інтерфейс меню та лаунчера виконано **російською мовою**.

---

<a id="quick-start"></a>
## 🚀 Швидкий старт

1. Завантажте **`AmongVisual.zip`** зі сторінки [Releases](https://github.com/MultiVisual/among-visual/releases/latest) і розпакуйте **`AmongVisual.exe`** та **`AmongVisual.dll`** в одну папку.
2. Запустіть **Among Us** через Steam.
3. Відкрийте **`AmongVisual.exe`** і натисніть **Подключить к игре**.
4. Натисніть **правий Shift** у грі, щоб відкрити меню Liquid Glass.

| Клавіша | Дія |
| :--- | :--- |
| **Правий Shift** (коротке натискання) | Відкрити або закрити меню |
| **F6** | Фоторежим |
| **F7** | Запустити салют |
| **F8** | Скопіювати чистий кадр у буфер обміну |
| **Коліщатко миші** | Зум камери, лише в лобі та Freeplay, якщо його ввімкнено |
| **Вычистить** / закриття лаунчера | Повернути стан гри та вивантажити модуль |

Усі чотири клавіші змінюються в меню. Під час гри тримайте лаунчер відкритим: разом із ним мод виходить із гри.

<details>
<summary><b>📁 Дані, конфіги, логи та приватність синхронізації</b></summary>

Усі налаштування, конфіги й логи зберігаються у `%AppData%\MultiVisuals\AmongVisual`:

| Шлях | Призначення |
| :--- | :--- |
| `AmongVisual.ini` | Поточні налаштування (атомарний запис через тимчасовий файл) |
| `AmongVisual.log` | Журнал роботи — перше місце для перевірки помилок |
| `configs\` | Іменовані профілі |

**Приватність і чесна гра (MQTT-синхронізація):**
- **Передається:** косметичний образ (прикраси, кольори, улюбленець, сліди, тег, статус зі списку, лічильник салютів) і SHA-256 відбиток вашого номера в лобі. Адреса каналу на сервері виводиться із SHA-256 хешу коду лобі.
- **Ніколи не передається:** чат, ролі, координати, нік, логіни, email, SteamID, FriendCode і сам код лобі. Як і за будь-якого підключення, сервер бачить вашу IP-адресу.
- **Обмеження:** пакети зашифровані (AES-256) і підписані (HMAC-SHA256), але ключ виводиться з коду лобі, а код короткий. Від випадкових спостерігачів це захищає; наполегливий може підібрати код, а кожен, хто його знає, може прочитати або підробити образи в цьому лобі. Не пишіть у тезі особисте.
- Чужі образи з’являються **лише** на гравцях, яких сама гра зараз вам показує. На прихованих стіною, темрявою, вентиляцією чи камуфляжем не малюється нічого, а живі ніколи не бачать привидів.

</details>

---

<a id="build"></a>
## 🛠️ Збірка з вихідного коду

Потрібен **Visual Studio** (Community або Build Tools) із компонентом розробки на **C++** та Windows SDK.

```bat
:: Збірка AmongVisual.exe і AmongVisual.dll у out\
build.bat

:: Збірка, усі тести й оновлення скріншотів у docs\
build.bat test

:: Або окремо
out\test.exe engine "C:\Program Files (x86)\Steam\steamapps\common\Among Us"
out\test.exe net
out\test.exe configs .\tmp_shots
out\test.exe overlay .\tmp_shots
out\test.exe menu .\docs
out\launcher_test.exe .\docs

:: За бажанням, потрібен інтернет: два умовні клієнти через публічні сервери
out\test.exe live
```

---

<a id="architecture"></a>
## 🧠 Архітектура

Меню живе в окремому layered-вікні, тому текст чіткий за будь-якої роздільної здатності. Косметика та HUD малюються в кадрі **Direct3D 11** самої гри. Мережею займається лаунчер і спілкується з модулем через спільну пам’ять (`Local\AmongVisual_net1_<pid>`), усередині гри сокети не відкриваються.

Код лежить у `src/`:

| Файли | Роль |
| :--- | :--- |
| `launcher.cpp`, `net_host.cpp`, `net_crypto.cpp` | Вікно лаунчера, підключення й відключення, TLS + MQTT, шифрування |
| `main.cpp` | Вхід модуля, клавіші, чисте вивантаження |
| `engine.cpp`, `il2cpp.h`, `scene.h` | Пошук символів IL2CPP за іменами, читання видимої сцени, повернення стану гри |
| `others.cpp`, `net_link.h` | Ігрова сторона обміну, спільна пам’ять |
| `look.cpp`, `codes.cpp`, `configs.cpp` | Пакет образу, коди `AMONG-1`, налаштування та профілі |
| `world.cpp` | Прикраси на правильній глибині, сніг і сліди як тимчасові об’єкти сцени |
| `cosmetics.cpp`, `solid.h`, `texture.cpp`, `paint.h` | 3D-моделі та матеріали: прикраси, сліди, улюбленці, салюти |
| `overlay.cpp`, `overlay.hlsl`, `filter.hlsl` | Перехоплення Present, погода, HUD, корекція кольору |
| `menu.cpp`, `preview.h`, `canvas.h`, `widgets.h`, `theme.h`, `measure.h` | Меню та дизайн-система MultiVisual |
| `skin.cpp` | Сім скінів персонажа: вибір анімації та кадру |
| `test.cpp` | Тести та скріншоти |

Інші папки: `models/` містить спрайти скінів, `blender/` — легкі моделі та скрипт для їх рендеру, `shared/` — палітри й карту іконок, `docs/` — скріншоти та опис дизайну.

Якщо оновлення гри прибере якийсь символ, це потрапить до `AmongVisual.log`, а вимкнеться лише функція, якій він потрібен.

---

<a id="community"></a>
## 🌐 Корисні посилання

<div align="center">

[![Discord](https://img.shields.io/badge/Discord-Multi_Visual-5865F2?style=for-the-badge&logo=discord&logoColor=white)](https://discord.gg/PhByFpv6pc)
[![Профіль MultiVisual](https://img.shields.io/badge/MultiVisual-%D0%9F%D1%80%D0%BE%D1%84%D1%96%D0%BB%D1%8C_GitHub-181717?style=for-the-badge&logo=github)](https://github.com/MultiVisual)
[![Changelog](https://img.shields.io/badge/Changelog-%D0%86%D1%81%D1%82%D0%BE%D1%80%D1%96%D1%8F_%D0%B7%D0%BC%D1%96%D0%BD-FFB03A?style=for-the-badge&logo=readthedocs&logoColor=111216)](CHANGELOG.md)
[![Повідомити про баг](https://img.shields.io/badge/Issues-%D0%9F%D0%BE%D0%B2%D1%96%D0%B4%D0%BE%D0%BC%D0%B8%D1%82%D0%B8_%D0%BF%D1%80%D0%BE_%D0%B1%D0%B0%D0%B3-E60039?style=for-the-badge&logo=github)](https://github.com/MultiVisual/among-visual/issues/new)
[![Third-Party](https://img.shields.io/badge/Credits-Third--Party-1E1F26?style=for-the-badge)](THIRD-PARTY.md)

</div>

---

<div align="center">
  <sub>Неофіційний фанатський проєкт — не пов’язаний і не схвалений Innersloth. Іконки: Font Awesome 5 Free Solid (SIL OFL 1.1).</sub>
</div>
