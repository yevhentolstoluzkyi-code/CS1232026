# ЛР 9. Білокопитий, КІ-31

**Пакети: версії, аудит, власний .deb і підписаний репозиторій**

## Середовище

| Параметр | Значення |
|---|---|
| Система | Ubuntu 24.04.5 LTS (x86_64), віртуальна машина Linux, не WSL |
| Ядро (`uname -r`) | 6.18.44 |
| gcc / dpkg / apt / lintian | 13.3.0 / 1.22.6 / 2.8.4 / 2.117.0 |
| Де виконано частину 4 | та сама віртуальна машина (з прибиранням за розділом 7.7) |

## Вивід `lab09-test.py`

```
OK   t_vercmp_basic
OK   t_vercmp_tilde
OK   t_vercmp_epoch_rev
OK   t_vercmp_invalid
OK   t_vercmp_dpkg
OK   t_vercmp_sort
OK   t_audit_stats
OK   t_audit_deps
OK   t_audit_leaves
OK   t_audit_provides
OK   t_audit_diff
OK   t_deb_meta
OK   t_deb_postrm
OK   t_deb_reproducible

14/14
```

## Що зроблено в коді

| Файл | Зміна |
|---|---|
| `debver.c` | TODO 1 — `debver_parse`: відмова для порожнього рядка й рядка з пробільними символами; епоха до **першої** `:` (лише цифри, межа `INT_MAX` перевіряється до множення); ревізія після **останнього** `-` (`strrchr`, непорожня, `[A-Za-z0-9.+~]`); версія автора між ними (непорожня, з цифри, `[A-Za-z0-9.+~-:]`); довжини ≥ `DEBVER_MAX` перевіряються **до** `memcpy`. |
| `debver.c` | TODO 2 — `debver_part_cmp`: чергування нецифрових шматків (посимвольно за `order()`) і цифрових (провідні нулі пропускаються, порівнюється довжина, потім `memcmp`). Без перетворення на число. |
| `pkgaudit.c` | TODO 3 — `parse_deps`: копія поля (`xstrdup`), `strtok_r` по `,`, вкладений `strtok_r` по `\|` зі своїм станом, `trim`, обрізання за `strcspn(" \t\n([<:")`, `free(copy)`. |
| `pkgaudit.c` | TODO 4 — `mark_used`: пакет позначається, якщо його назва = назва залежності або його `Provides` (розібраний тією самою `parse_deps`) містить цю назву; сам пакет пропускається. |
| `debian/control` | TODO 5a: `Architecture: any`, `Depends: ${shlibs:Depends}, ${misc:Depends}`, короткий і довгий опис. |
| `debian/conffiles` | TODO 5b: `/etc/pkgaudit.conf`. |
| `debian/postrm` | TODO 5c: `purge` → `rm -rf "${DPKG_ROOT:-}/var/lib/pkgaudit"`; решта відомих аргументів — нічого; невідомий → stderr, `exit 1`. |
| `pkgaudit.conf`, `debian/changelog` | Частина 4: `lab09-pkgtools` у рядку `keep`, запис `1.1-1`. |
| `debian/*`, `rpm/*.spec` | Ім'я мейнтейнера. |

Крім тестів курсу, `vercmp` перевірено проти `dpkg --compare-versions` на **20 000** випадкових пар, зокрема з тильдами, епохами, ревізіями й числами з 23 цифр. Розбіжностей немає.

## Частина 1. Версії

**Питання 1.** З епохою: `bison 2:3.8.2+dfsg-1ubuntu0.24.04.1`, `bsdutils 1:2.39.3-9ubuntu6.7`. З тильдою: `cpp-13 13.3.0-6ubuntu2~24.04.1`, `containerd.io 2.4.2-4~ubuntu.24.04~noble`.

`xz-utils` = `5.6.1+really5.4.5-1ubuntu0.4`. Епохи немає (0). Версія автора — `5.6.1+really5.4.5`, ревізія `1ubuntu0.4`: перша ревізія Debian (`1`), а далі `ubuntu0.4` — четверте оновлення Ubuntu поверх неї (`0` — пакет не ребазувався на новішу ревізію Debian).

Відкат до коду 5.4.5 після бекдору записали як `5.6.1+really5.4.5`, бо версії мусять **лише зростати**: система, де вже стоїть 5.6.1, інакше не «оновилася» б до 5.4.5, адже 5.4.5 < 5.6.1. `+` має вагу більшу за кінець рядка, тож `5.6.1+really5.4.5 > 5.6.1` (dpkg підтвердив: «так»), а слово `really` показує людині, який код насправді всередині. Альтернатива — епоха (`1:5.4.5`), але вона назавжди лишається у версії пакета.

`git-man (>> 1:2.43.0), git-man (<< 1:2.43.0-.)` допускає **будь-яку ревізію версії автора 2.43.0**: `1:2.43.0-1`, `1:2.43.0-1ubuntu7.5` тощо. Нижня межа `>> 1:2.43.0` відсікає саму 2.43.0 без ревізії і все старіше, бо будь-яка ревізія більша за порожню. Верхня межа `-.`: ревізія `.` більша за ревізію з будь-якої цифри (`.` порівнюється з цифрою: нецифровий шматок `.` > порожнього) — тобто будь-яка ревізія `1…`, `9…` менша за `.`. А версія автора 2.43.1 вже більша за `2.43.0-.` (порівняння доходить до `0` < `1` у версії автора). Так тримають `git` і `git-man` з одного вихідного пакета разом, не прив'язуючись до точної ревізії.

**Питання 2.** За зростанням (вивід `vercmp sort`):

```
1.0~rc1  <  1.0  <  1.0-1~bpo1  <  1.0-1  <  1.0-1ubuntu1  <  0:1.0-2  <  1.0+dfsg  <  1:0.9
```

* `1.0~rc1 < 1.0`: версія автора, шматки `1`=`1`, `.`=`.`, `0`=`0`, далі `~` проти кінця рядка; `~` менша навіть за кінець.
* `1.0 < 1.0-1~bpo1`: версії автора рівні; ревізія `""` проти `1~bpo1`. Порожній цифровий шматок = 0 < 1.
* `1.0-1~bpo1 < 1.0-1`: ревізії `1~bpo1` і `1`: `1`=`1`, далі `~` < кінця. Тому бекпорти (`~bpo`) поступаються звичайному пакету.
* `1.0-1 < 1.0-1ubuntu1`: ревізія `1` проти `1ubuntu1`: після `1` кінець (вага 0) проти `u` (код літери) → менше.
* `1.0-1ubuntu1 < 0:1.0-2`: `0:` — та сама епоха 0; ревізія `1ubuntu1` проти `2`: 1 < 2.
* `0:1.0-2 < 1.0+dfsg`: версія автора `1.0` проти `1.0+dfsg`: після `0` кінець (0) проти `+` (знак, після всіх літер) → менше. Ревізія вже не важить.
* `1.0+dfsg < 1:0.9`: епоха 0 < 1 — далі нічого не порівнюється.

`strcmp("1.10", "1.9")` порівнює **байти**: на третьому символі `'1'` (0x31) < `'9'` (0x39), тож 1.10 < 1.9. dpkg бачить шматки `1`, `.`, `10` і `1`, `.`, `9`, і 10 > 9 **як число**.

Збірка з git від 1 листопада 2026 року між 0.9 і майбутньою 1.0: **`1.0~git20261101.abc1234`** (тильда: «перед 1.0», і будь-який реліз-кандидат `1.0~rc1` теж буде пізніше, бо `g` < `r`). Варіант `0.9+git20261101.abc1234` (> 0.9, < 1.0) теж коректний, але він каже «після 0.9», а не «шлях до 1.0». Перевірено `vercmp sort`.

У **semver** `1.0.0-rc1 < 1.0.0`: дефіс там означає «передреліз», і стандарт так і визначає порядок. У **dpkg** дефіс — це роздільник **ревізії Debian**: `1.0-rc1` — версія автора `1.0` з ревізією `rc1`, а будь-яка непорожня ревізія більша за порожню, тож `1.0-rc1 > 1.0`. Передреліз у Debian записують тильдою: `1.0~rc1`.

## Частина 2. Аудит

| Показник | Ваша система | Контейнер / ВМ |
|---|---|---|
| Пакетів (installed) | 1 222 | — (ч. 4 у тій самій системі) |
| Місця, МіБ (total_mib) | 4 609,7 | |
| Листків і їхній розмір, МіБ | 121; 1 035,9 | |
| Пакетів, встановлених вручну | 1 056 | |
| Три найбільші листки | `fonts-noto-cjk-extra` (209 МіБ), `pandoc` (190 МіБ), `docker-ce` (110 МіБ) | |

**Питання 3.** Встановлено 1 222 пакети на 4 609,7 МіБ; найбільші — `fonts-noto-cjk-extra` (214 323 КіБ), `openjdk-21-jre-headless` (198 645 КіБ), `pandoc` (194 555 КіБ) (`pkgaudit stats`, поле `Installed-Size` у КіБ). Абзаців у `/var/lib/dpkg/status` — 1 223.

Абзаців у `status` може бути більше, ніж показує `pkgaudit stats`, бо `status` містить **усі пакети, про які dpkg пам'ятає**, а не лише встановлені: `deinstall ok config-files` (видалено без purge, лишилися налаштування), `hold ok installed` (встановлено, але утримується — у моїй системі 1 такий), напіввстановлені й ті, що чекають налаштування. `pkgaudit` рахує лише `Status: install ok installed`.

Вручну встановлено 1 056 пакетів (`apt-mark showmanual`). apt знає, що решту поставлено **автоматично**, із власного файла `/var/lib/apt/extended_states`: для кожного пакета, який apt ставив як залежність, там запис `Auto-Installed: 1`. dpkg цього не знає, це стан apt (команди `apt-mark auto/manual`).

**Питання 4.** Найбільші листки: `fonts-noto-cjk-extra` (214 323 КіБ), `pandoc` (194 555 КіБ), `docker-ce` (112 785 КіБ), `valgrind` (76 943 КіБ). Потрібні: це кінцеві програми й набори шрифтів, які ставили свідомо (`pandoc` — для перетворення документів, `valgrind` — для ЛР 5–6, `docker-ce` — для контейнерів, шрифти CJK — для LibreOffice/TeX), тож від них ніхто й не мав залежати. Видаляти їх лише тому, що вони листки, не можна: листок означає «ніщо інше не потребує», а не «ніхто не користується». `apt-get -s autoremove` для цієї системи нічого не пропонує видалити.

`postfix` у тестовій базі не листок, бо від нього залежать **через віртуальний пакет**: `postfix` має `Provides: mail-transport-agent`, а інший пакет (наприклад, `mailutils`) — `Depends: … | mail-transport-agent`. `mark_used` бачить залежність від `mail-transport-agent`, знаходить `postfix` за його `Provides` і позначає як потрібний.

Листки й `apt autoremove` — різні речі. `autoremove` прибирає пакети, позначені як **автоматичні**, від яких більше ніщо не залежить (за `Depends`/`Recommends` з урахуванням налаштувань apt). Листки ж — **усі** пакети без залежних, незалежно від того, хто їх поставив. Тому листок, встановлений вручну, `autoremove` не чіпає ніколи (див. `apt-get -s autoremove` у `measure.log`).

Свідомо встановлений пакет майже завжди листок, бо ми ставимо **кінцеві програми** (htop, git, vim), а від програм рідко хтось залежить. Залежать від бібліотек і допоміжних пакетів, які apt підтягнув автоматично.

## Частина 3. Пакет

`dpkg-deb -I` мого пакета:

```
 new Debian package, version 2.0.
 size 12912 bytes: control archive=1272 bytes.
      19 bytes,     1 lines      conffiles
     553 bytes,    15 lines      control
     256 bytes,     4 lines      md5sums
     919 bytes,    23 lines   *  postrm               #!/bin/sh
 Package: lab09-pkgtools
 Version: 1.0-1
 Architecture: amd64
 Maintainer: Volodymyr Bilokopytyi <vovan081205@gmail.com>
 Installed-Size: 62
 Depends: libc6 (>= 2.38)
 Section: admin
 Priority: optional
 Description: compare Debian versions and audit the dpkg database
  vercmp compares Debian package versions with the same algorithm as
  dpkg --compare-versions and sorts lists of versions.
  .
  pkgaudit reads the dpkg status database and reports disk usage,
  direct dependencies, leaf packages that nothing else depends on, and
  changes since a saved snapshot.
```

lintian, **каркас**:

```
E: arch-independent-package-contains-binary-or-object [usr/bin/pkgaudit]
E: arch-independent-package-contains-binary-or-object [usr/bin/vercmp]
E: description-too-short TODO
E: extended-description-is-empty
E: file-in-etc-not-marked-as-conffile [etc/pkgaudit.conf]
W: file-missing-in-md5sums etc/pkgaudit.conf [md5sums]
W: maintainer-script-empty [postrm]
W: initial-upload-closes-no-bugs …, no-manual-page ×2, uses-dpkg-database-directly
```

lintian, **моя версія**: лише попередження `initial-upload-closes-no-bugs`, `no-manual-page` (pkgaudit, vercmp) і `uses-dpkg-database-directly`. Помилок немає.

**Таблиця відтворюваності:**

| Збірка | sha256 (перші 16 символів) |
|---|---|
| з SOURCE_DATE_EPOCH, перша | `8793aabe9d1595ae` |
| з SOURCE_DATE_EPOCH, друга (після `touch *.c`) | `8793aabe9d1595ae` (той самий) |
| без нього, перша | `079f2e93e3a7969f` |
| без нього, друга | `60edf105fcf6b438` (інший) |

**Питання 5.** `Depends: libc6 (>= 2.38)`. `objdump -T` показує, що `pkgaudit` імпортує `__isoc23_sscanf` і `__isoc23_strtol` з версією символу **GLIBC_2.38**, а `vercmp` — найновіший `__libc_start_main@GLIBC_2.34`. `dpkg-shlibdeps` бере для кожної бібліотеки **найновішу версію символу**, яку використовує хоч один файл пакета, і за файлом `symbols` пакета `libc6` перетворює її на мінімальну версію пакета: 2.38.

Символи `__isoc23_*` з'являються, бо `#define _GNU_SOURCE` у glibc 2.38+ вмикає поведінку C23: `strtol`/`sscanf` приймають префікс `0b`, і заголовки перенаправляють виклики на нові варіанти. Із `_POSIX_C_SOURCE 200809L` замість `_GNU_SOURCE` компілятор кличе старі `sscanf`/`strtol` (`GLIBC_2.2.5`), найновішим лишається `__libc_start_main@GLIBC_2.34`, і **Depends стає `libc6 (>= 2.34)`** (перевірено й повернуто). Мінімальну версію бібліотеки визначає не автор, а версії символів, які програма використовує.

Помилки lintian у каркасі:
* `arch-independent-package-contains-binary-or-object` — `Architecture: all` (пакет «для всіх архітектур»), але всередині машинний код x86-64, і на arm64 він не запуститься. Потрібно `any`.
* `description-too-short` і `extended-description-is-empty` — короткий опис «TODO» і немає довгого опису.
* `file-in-etc-not-marked-as-conffile` — `/etc/pkgaudit.conf` не в `conffiles`, і dpkg під час оновлення мовчки затер би зміни адміністратора.
* (попередження) `file-missing-in-md5sums` — Makefile рахує md5 лише для `usr/` (conffiles dpkg перевіряє окремо), а `maintainer-script-empty` — у `postrm` нічого не робиться.

`uses-dpkg-database-directly`: lintian знайшов у бінарнику рядок `/var/lib/dpkg/status`. Формат бази — **внутрішня справа dpkg**, він може змінитися (і змінювався: файли `available`, `triggers`, `updates/`, журнали, незавершені транзакції). Правильно читати через `dpkg-query`, яке враховує все це і блокування бази.

**Питання 6.** Без `SOURCE_DATE_EPOCH` дві збірки відрізняються **часовими мітками**:
* `ar tv` — заголовки членів архіву (`debian-binary`, `control.tar.xz`, `data.tar.xz`) мають час збирання (у мене `Dec 12 21:00`, UTC) у кожній збірці свій;
* `dpkg-deb -c` — mtime файлів і каталогів у `data.tar` — це момент `make install` (без SDE), а з SDE — дата з changelog (`Mon, 02 Nov 2026 10:00:00 +0200`, у `dpkg-deb -c` — `2026-11-02 08:00`, бо час показано в UTC): dpkg-deb «затискає» (clamp) всі mtime до `SOURCE_DATE_EPOCH`;
* через інші байти мток стиснуті `control.tar.xz` різняться (у цих двох збірках `control.tar.xz` випадково вийшов однакового розміру, 1268 байтів, а `data.tar.xz` — 11 440 і 11 436 байтів).

Вміст файлів однаковий: компілятор і `strip` (з `--remove-section=.comment/.note`) дають ті самі байти.

Дату беруть **з changelog**, бо це частина **вихідних текстів**: вона однакова для кожного, хто збирає цю версію, на будь-якій машині, і змінюється лише з новою версією. Дата коміту є лише в клоні git, а пакет вихідних текстів (`.dsc` + tar) git не містить, тож у звичайного збирача її просто немає. До того ж один і той самий код можна отримати з різних комітів (rebase, cherry-pick).

xz: бекдор 2024 року був лише в **релізному tar-архіві** (змінений `m4/build-to-host.m4`), а не в git. Відтворюваність сама по собі **не** зловила б його: усі, хто збирав з того самого архіву, отримали б однакові заражені байти. Але якби дистрибутив вимагав, щоб і архів відтворювано генерувався з тегу git (`git archive`/`make dist`), а пакет — із нього, незалежна перезбірка з git дала б **інші байти**, ніж офіційний пакет, і невідповідність вказала б на підміну. Без відтворюваності таку різницю неможливо відрізнити від «просто інший час збирання».

## Частина 4. Репозиторій, встановлення й оновлення

Фрагменти з `measure.log`:

```
$ apt policy lab09-pkgtools
lab09-pkgtools:
  Installed: (none)
  Candidate: 1.0-1
  Version table:
     1.0-1 500
        500 file:/srv/lab09-repo ./ Packages

$ ls /etc/pkgaudit.conf*
/etc/pkgaudit.conf
/etc/pkgaudit.conf.dpkg-dist

$ diff /etc/pkgaudit.conf /etc/pkgaudit.conf.dpkg-dist
< keep = openssh-server sudo
< keep = vim
---
> keep = openssh-server sudo lab09-pkgtools

$ pkgaudit diff
+ htop 3.3.0-4build1
^ lab09-pkgtools 1.0-1 -> 1.1-1
+ libnl-3-200 3.7.0-0.3build1.1
+ libnl-genl-3-200 3.7.0-0.3build1.1
summary added 3 removed 0 upgraded 1 downgraded 0

$ dpkg -l lab09-pkgtools | tail -1     # після remove
rc  lab09-pkgtools 1.1-1  amd64  compare Debian versions and audit the dpkg database
```

(У методичці оновлення — `apt upgrade`. Скрипт робить `apt-get install --only-upgrade lab09-pkgtools` з тим самим `--force-confold`, щоб не оновлювати разом усю систему. Для пакета результат той самий.)

**Питання 7.** У `Packages` порівняно з `DEBIAN/control` з'явилися:
* `Filename` — шлях до `.deb` відносно кореня репозиторію (звідки завантажувати);
* `Size` — розмір файла (apt знає, скільки завантажувати, і перевіряє);
* `MD5sum`, `SHA1`, `SHA256`, `SHA512` — хеші **самого `.deb`**: за ними apt перевіряє завантажений файл.

Підписано лише **`InRelease`** (`Release` з вбудованим підписом ключем репозиторію). Ланцюг такий: підпис → `InRelease` містить SHA256 файлів `Packages`/`Packages.gz` → `Packages` містить SHA256 кожного `.deb`. Мій `.deb` сам не підписаний, але його хеш записано в підписаному ланцюзі: змінити пакет можна, лише змінивши `Packages`, а тоді й `InRelease`, а без секретного ключа новий підпис не зробити.

`Signed-By` безпечніший за спільну в'язку `trusted.gpg`: ключ зі спільної в'язки apt приймає для **будь-якого** репозиторію. Тоді власник мого ключа (чи будь-хто, хто його вкраде) міг би підписати підроблений `InRelease` для `archive.ubuntu.com` і підмінити `libc6`. `Signed-By` прив'язує ключ до **одного** джерела: мій ключ дійсний лише для `file:/srv/lab09-repo`.

**Питання 8.** Після оновлення з'явився **`/etc/pkgaudit.conf.dpkg-dist`**. Конфігураційний файл змінили з обох боків: адміністратор (дописав `keep = vim`) і автор пакета (новий рядок `keep`). dpkg бачить це за md5 зі свого запису conffiles. `--force-confold` = «залишити свій варіант»: `/etc/pkgaudit.conf` лишився адміністраторським, а нову версію від пакета dpkg поклав поруч як `.dpkg-dist`, щоб адміністратор злив зміни сам.

Без `--force-confold` dpkg **зупинився б і запитав** (Y/I/N/O/D/Z: встановити версію пакета / лишити свою / показати diff / відкрити shell). Якби конфіг не змінювали, md5 файла збігся б із тим, що поставив пакет, і dpkg **мовчки замінив би** його новою версією без питань.

`pkgaudit diff` показав `+ htop` і дві бібліотеки `libnl-*` як нові пакети і `^ lab09-pkgtools 1.0-1 -> 1.1-1`. `htop` потягнув `libnl-3-200` і `libnl-genl-3-200`, бо вони в його **`Depends`** (htop читає статистику ядра через netlink: delay accounting). `--no-install-recommends` вимикає лише `Recommends` (у htop їх немає, а `lm-sensors`, `lsof`, `strace` — це `Suggests`, які apt і так не ставить), а `Depends` ставляться завжди.

Після `remove` стан пакета — **`rc`**: бажаний стан `r` (removed), фактичний `c` (config-files). Програми видалено, а conffiles (`/etc/pkgaudit.conf`, `.dpkg-dist`) і `/var/lib/pkgaudit` лишилися, бо `postrm remove` нічого не робить. `purge` видалив conffiles і запис пакета з бази (`dpkg -l` його вже не знаходить), а мій `postrm purge` видалив `/var/lib/pkgaudit` зі знімками, про які dpkg не знав.

**Питання 9.**

| Підробка | Повідомлення apt | Що виявило |
|---|---|---|
| 1. `InRelease`: `Suite: lab10` | `W: GPG error: file:/srv/lab09-repo ./ InRelease: The following signatures were invalid: BADSIG B5FCEF60FF1A827F Lab09 repo (Bilokopytyi) …` | підпис у самому `InRelease` не відповідає зміненому тексту |
| 2. `Packages`: `Version: 9.9-1` | `E: Failed to fetch …/Packages.gz  Hash Sum mismatch`, далі `Hashes of expected file` / `Hashes of received file` (`Filesize: 800` / `801`) | SHA256 `Packages(.gz)` у підписаному `InRelease` |
| 3. `.deb` + 1 байт | `E: Failed to fetch …/pool/lab09-pkgtools_1.1-1_amd64.deb  Hash Sum mismatch`, `Filesize: 13008` очікувано, `13009` отримано | SHA256 і `Size` пакета в `Packages` |

Чого цей ланцюг **не** захищає: **повтор (replay) і заморожування**. Зловмисник, що контролює дзеркало чи мережу, може роздавати **старий, але чесно підписаний** `InRelease` зі старими версіями з відомими вразливостями. Підпис дійсний, і apt «оновлення» просто не побачить. Захист — поле `Valid-Until` у `Release` (apt відкидає прострочений) і перевірка, що дата не йде назад. У нашому `Release` `Valid-Until` немає. Ланцюг також не захищає від шкідливого пакета, який підписав сам власник ключа, і від витоку ключа.

Якби секретний ключ потрапив у pull request (публічний репозиторій), будь-хто міг би підписати ним `InRelease` з будь-якими пакетами, і кожен клієнт з моїм `Signed-By` встановив би їх від root. Ключ довелося б **відкликати** (revocation certificate), видалити з `/etc/apt/keyrings` у всіх клієнтів, створити новий і перепідписати репозиторій. Видалити коміт недостатньо: історія git і форки вже його містять. Тому ключ лежить в окремому `~/.lab09-gnupg` поза репозиторієм.

## Частина 5. RPM

```
$ rpm -qp --requires …x86_64.rpm
config(lab09-pkgtools) = 1.0-1
libc.so.6()(64bit)
libc.so.6(GLIBC_2.14)(64bit)  … (GLIBC_2.2.5) (GLIBC_2.3) (GLIBC_2.3.4) (GLIBC_2.34) (GLIBC_2.38) (GLIBC_2.4)
rpmlib(CompressedFileNames) <= 3.0.4-1 …
rtld(GNU_HASH)
$ rpm -qpc …
/etc/pkgaudit.conf
```

**Питання 10.** `.deb` записує залежність **від пакета**: `libc6 (>= 2.38)`. dpkg-shlibdeps уже переклав «потрібні символи» на «назва пакета + мінімальна версія», і apt шукає пакет з такою назвою (чи `Provides`) і версією. `.rpm` записує залежності **від можливостей (capabilities)**, тобто від самих бібліотек і версій їхніх символів: `libc.so.6(GLIBC_2.38)(64bit)` — кожну версію символу окремим рядком. Пакет `glibc` у Fedora має відповідні `Provides`, які `rpmbuild` згенерував з його файлів, і dnf шукає пакет, що **надає** цю можливість. Назва пакета бібліотеки в `.rpm` не записується взагалі.

| Секція spec | Відповідник у Debian і Makefile |
|---|---|
| `%prep` (`%autosetup`) | розпакування вихідного архіву (у Debian — `dpkg-source -x` / `.orig.tar`) |
| `%build` (`%make_build vercmp pkgaudit CFLAGS=…`) | ціль `all` Makefile (`make` → `vercmp`, `pkgaudit`) |
| `%install` (`%make_install`) | `make install DESTDIR=build/root` у цілі `deb` |
| `%files` | список файлів у `build/root` (у Debian — усе, що лежить у дереві пакета; `dpkg-deb --build`) |
| `%config(noreplace) /etc/pkgaudit.conf` | `debian/conffiles`. `noreplace` — як dpkg з `confold`: змінений адміністратором файл не замінюється, нова версія лягає як `.rpmnew` (аналог `.dpkg-dist`) |
| `%license debian/copyright` | `debian/copyright` → `/usr/share/doc/…/copyright` |
| `%changelog` | `debian/changelog` |
| автоматичні `Requires` | `dpkg-shlibdeps` → `${shlibs:Depends}` |

## Зведена таблиця

| Показник | Значення |
|---|---|
| Система, ядро, версії gcc, dpkg, apt; де виконано ч. 4 | Ubuntu 24.04.5 (ВМ), 6.18.44, gcc 13.3.0, dpkg 1.22.6, apt 2.8.4; ч. 4 — там само |
| lab09-test.py | 14/14 |
| Пакетів / МіБ / листків на вашій системі | 1 222 / 4 609,7 / 121 |
| Depends вашого пакета; розмір .deb і Installed-Size | `libc6 (>= 2.38)`; 12 912 Б (12,9 КБ); 62 |
| lintian: каркас / ваша версія | 5 E + 6 W / 0 E + 4 W |
| Хеші двох збірок з SOURCE_DATE_EPOCH і без нього (збігаються?) | так / ні |
| pkgaudit diff після оновлення: рядки й підсумок | + htop, + libnl-3-200, + libnl-genl-3-200, ^ lab09-pkgtools; added 3 upgraded 1 |
| Повідомлення apt для трьох підробок | BADSIG / Hash Sum mismatch (Packages) / Hash Sum mismatch (.deb) |
| rpm -qp --requires: рядки з GLIBC | GLIBC_2.14, 2.2.5, 2.3, 2.3.4, 2.34, 2.38, 2.4 |

## Висновки

Утиліту на **50 серверів кафедри** я поширював би **власним підписаним репозиторієм APT**, як у частині 4, а не копіюванням файлів. Пакет збирається відтворювано в CI (з тегу git, `SOURCE_DATE_EPOCH`, `lintian` без помилок) і публікується скриптом на внутрішній сервер, а не на `file:`. Ключ репозиторію живе лише на машині збирання (краще на апаратному токені), окремо від ключів людей. На кожен сервер система керування конфігурацією (Ansible) кладе один `.sources` з **`Signed-By`** на цей ключ і ставить пакет. Оновлення приходять звичайним `apt upgrade`/`unattended-upgrades`, а налаштування адміністратора захищені `conffiles`. У `Release` я додав би `Valid-Until`, щоб підробку «старим InRelease» було видно.

Щоб переконатися, що **нічого зайвого** не з'явилося: зберегти еталонний знімок (`pkgaudit snapshot`) після налаштування і регулярно (cron/таймер systemd) робити `pkgaudit diff` проти нього. Будь-яке `+`/`^`, якого немає в плані змін, — привід розбиратися. Також `apt-mark showmanual` порівнювати з затвердженим списком, `pkgaudit leaves` — шукати непотрібні листки, а `dpkg --verify` — ловити змінені файли пакетів (поза conffiles). Звіти з усіх 50 машин збираються централізовано, тож розбіжність між серверами видно одразу.
