# ЛР 9. Шетілова, КІ-31

## 1. Середовище

- Система: Ubuntu 26.04.1 LTS у WSL 2 на Windows (шлях «Windows 10/11 → WSL 2» з розділу 2 умови)
- Ядро (`uname -r`): 6.18.58.1-microsoft-standard-WSL2
- gcc 15.2.0 (Ubuntu 15.2.0-16ubuntu1), dpkg 1.23.7, apt 3.2.2
- Частину 4 виконано в самій WSL 2 (окремих контейнера чи ВМ не було); після роботи систему прибрано: `htop` видалено командою purge, файл `/etc/apt/sources.list.d/lab09.sources` і ключ `/etc/apt/keyrings/lab09-repo.gpg` видалено
- Збірка `make` без попереджень з `-Wall -Wextra`

## 2. Реалізація і результати `lab09-test.py`

Що дописано в каркасі:

- `debver_parse` (TODO 1): один прохід по рядку знаходить першу двокрапку й останній дефіс, потім перевіряються епоха (лише цифри, не більше `INT_MAX`), ревізія та версія автора (символи, довжини, перша цифра)
- `debver_part_cmp` (TODO 2): нецифрові шматки порівнюються за вагою `order()`, цифрові — як числа без перетворення на `int` (пропуск провідних нулів, потім порівняння довжини й цифр)
- `parse_deps` (TODO 3): розбір копії поля по `,` і `|`, обрізання пробілів і всього, що йде після пробілу, `(`, `[`, `<`, `:`
- `mark_used` (TODO 4): пакет потрібен, якщо збігається назва або назва є в його `Provides`; залежність від самого себе не рахується
- `debian/control`, `debian/conffiles`, `debian/postrm` (TODO 5a–5c)

Ручна перевірка частини 1: `./vercmp show 1:2.43.0-1ubuntu7` → епоха 1, версія автора 2.43.0, ревізія 1ubuntu7; `./vercmp show 3:1.2-3-4ubuntu1` → версія автора 1.2-3, ревізія 4ubuntu1 (ревізія береться після останнього дефіса); `./vercmp a1.0 eq 1.0` і `./vercmp '1.0 2' eq 1.0` повертають код 2. Сортування `1.10-1, 1.9-1, 1.0~rc1-1, 1:0.1-1, 1.0-1` дало `1.0~rc1-1, 1.0-1, 1.9-1, 1.10-1, 1:0.1-1`.

Усі 14 тестів проходять: **14/14**.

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

## 3. Вимірювання

### 3.1. Аудит системи (розділ 5.5)

| Показник | Ваша система | Контейнер / ВМ |
| --- | --- | --- |
| Пакетів (installed) | 801 | — (частина 4 виконана в тій самій WSL 2) |
| Місця, МіБ (total_mib) | 2244,4 | — |
| Листків і їхній розмір, МіБ | 11 листків, 93,7 МіБ (95 991 КіБ) | — |
| Пакетів, встановлених вручну | 41 | — |
| Три найбільші листки | valgrind (83,0 МіБ), lintian (6,9 МіБ), strace (2,3 МіБ) | — |

Після встановлення `lab09-pkgtools` листків стало 12 (96 049 КіБ), а `pkgaudit snapshot` зберіг 802 пакети.

### 3.2. Відтворюваність збірки (розділ 6.4)

| Збірка | sha256 (перші 16 символів) |
| --- | --- |
| з SOURCE_DATE_EPOCH, перша | 2ef8c4dd4d8c015d |
| з SOURCE_DATE_EPOCH, друга | 2ef8c4dd4d8c015d |
| без нього, перша | 507e799ea7d52838 |
| без нього, друга | 850169f13605c19e |

Між збірками без `SOURCE_DATE_EPOCH` було ≈ 10 секунд паузи.

## 4. Відповіді на питання

### 1. Епохи, тильди, xz-utils і git-man

У моїй системі епоху мають `bash-completion 1:2.16.0-8build1` і `bsdutils 1:2.41.3-3ubuntu2.2`. Тильда є в `apparmor 5.0.2-0ubuntu1~26.04.1` і `coreutils-from-uutils 0.0.0~ubuntu25`.

Версію `xz-utils 5.8.3-1ubuntu0.1` я розбираю так: епохи немає, тому вона 0; `5.8.3` — версія автора; `1ubuntu0.1` — ревізія, де `1` — ревізія Debian, а `ubuntu0.1` — зміна, яку Ubuntu додала поверх неї (оновлення безпеки).

Коли у випусках 5.6.0 і 5.6.1 знайшли бекдор, пакет треба було повернути до коду 5.4.5. Номер версії просто зменшити не можна: apt порівнює версії й не запропонує «оновлення» на меншу, тож користувачі зі зламаною версією лишилися б на ній. Тому записали `5.6.1+really5.4.5`: після спільного початку `5.6.1` в старої версії рядок закінчується (вага 0), а в нової стоїть `+`, і її вага більша, тож нова версія вважається більшою. Код усередині при цьому старий. Збільшувати епоху не стали, бо її не можна зменшити назад: вона лишилася б у версії назавжди.

Пара `git-man (>> 1:2.53.0)` і `git-man (<< 1:2.53.0-.)` допускає лише ті версії `git-man`, у яких епоха 1 і версія автора 2.53.0, а ревізія будь-яка: `>> 1:2.53.0` означає «більше за версію без ревізії», тобто ревізія має бути непорожньою. Так пакет `git` прив'язаний до `git-man` того самого випуску. Для верхньої межі взято `-.`, бо в порівнянні знак `.` має вагу після всіх літер і цифр: жодна справжня ревізія (вона починається з цифри чи літери) не буде більшою за `.`, тож усі ревізії 2.53.0 лежать у межах. Такої «найбільшої ревізії» в числовому вигляді записати не можна.

### 2. Порядок версій

За зростанням: `1.0~rc1` < `1.0` < `1.0-1~bpo1` < `1.0-1` < `1.0-1ubuntu1` < `0:1.0-2` < `1.0+dfsg` < `1:0.9`. Саме так їх розташував `./vercmp sort`. Пояснення по кроках:

- `1.0~rc1` менша за `1.0`: після спільного `1.0` в першої стоїть тильда (вага −1), у другої кінець рядка (вага 0).
- `1.0` менша за `1.0-1~bpo1`: версії автора однакові, ревізія в першої порожня (числовий шматок 0), у другої починається з 1.
- `1.0-1~bpo1` менша за `1.0-1`: після `1` у першої тильда, у другої кінець рядка.
- `1.0-1` менша за `1.0-1ubuntu1`: після `1` у першої кінець (0), у другої літера.
- `1.0-1ubuntu1` менша за `0:1.0-2`: епохи рівні (відсутня епоха — це 0), версії автора однакові, а ревізії розрізняє перша цифра: 1 < 2.
- `0:1.0-2` менша за `1.0+dfsg`: у версії автора `1.0+dfsg` після `1.0` іде `+`, вага якого більша за кінець рядка, тому ревізія вже не дивиться.
- `1:0.9` найбільша: епохи порівнюються першими, 1 > 0.

`strcmp` для `1.10` і `1.9` дає неправильний порядок, бо порівнює байти: перша відмінність — `1` проти `9`, тож `1.10` виходить меншою. dpkg порівнює числові шматки як числа, і 10 більше за 9.

Версія збірки з git від 1 листопада 2026 року, яка має бути після 0.9 і перед майбутньою 1.0: `0.9+git20261101`. Вона більша за `0.9` (після `0.9` стоїть `+`, а не кінець рядка) і менша за `1.0` (перший числовий шматок 0 менший за 1). Якщо ця збірка є передвипуском саме 1.0, то підходить і `1.0~git20261101`: тильда ставить її перед `1.0`, а перше число 1 більше за 0.

У semver `1.0.0-rc1` менша за `1.0.0` за спеціальним правилом для передвипускних версій після дефіса. У dpkg дефіс відокремлює ревізію, тому `1.0-rc1` — це версія автора `1.0` і ревізія `rc1`, а непорожня ревізія більша за порожню. Щоб позначити передвипуск, у dpkg потрібна тильда: `1.0~rc1`.

### 3. Пакети, місце, ручне встановлення

У моїй системі встановлено 801 пакет, разом вони займають 2244,4 МіБ. Три найбільші: `llvm-21-dev` (368,5 МіБ), `snapd` (140,2 МіБ) і `libllvm21` (132,2 МіБ). Кількість абзаців `Package:` у `/var/lib/dpkg/status` теж 801, бо всі пакети тут у стані `install ok installed`.

Загалом абзаців у `status` може бути більше, ніж друкує `pkgaudit stats`, бо `pkgaudit` рахує лише пакети зі статусом `install ok installed`. Приклад з моєї роботи є в розділі 6: після `apt remove` пакет `lab09-pkgtools` мав у `dpkg -l` стан `rc`. Його абзац лишається в `status` (`deinstall ok config-files`), але встановленим пакет уже не вважається, і `pkgaudit` його б не порахував.

Вручну я поставила 41 пакет (`apt-mark showmanual`). Решту apt вважає автоматично встановленою: він зберігає позначку «автоматично» для кожного пакета у файлі `/var/lib/apt/extended_states`. Пакети, які я поставила командою `apt install`, цієї позначки не мають, а ті, що підтягнулися як залежності, мають. Завдяки цьому apt знає, які пакети можна прибрати, коли зникає остання залежність.

### 4. Листки

Три найбільші листки на моїй системі: `valgrind` (83,0 МіБ), `lintian` (6,9 МіБ) і `strace` (2,3 МіБ). `lintian` і `rpm` потрібні мені саме для цієї роботи, `strace` я використовувала раніше для вимірювань, а `valgrind` потрібен лише час від часу для перевірки пам'яті. Якщо він не знадобиться, його можна прибрати й звільнити 83 МіБ. Серед решти листків є також метапакети `ubuntu-minimal` і `ubuntu-wsl` (по 14 КіБ), які нічого не містять, але ставляться на систему разом з іншими.

У тестовій базі `lab09-test.py` пакет `postfix` не листок, хоч за назвою від нього ніщо не залежить: він має в полі Provides віртуальний пакет `mail-transport-agent`, а від нього залежить `app-a`. Залежність від віртуального пакета задовольняє саме `postfix`, тож мій `mark_used` розбирає Provides тією самою `parse_deps` і позначає `postfix` як потрібний. Пошук лише за назвою пакета його б пропустив.

Листки не збігаються з тим, що прибере `apt autoremove`. Листок — це пакет, від якого не залежить жоден інший, незалежно від того, хто його поставив. `autoremove` прибирає лише автоматично встановлені пакети, які вже нікому не потрібні, а вручну встановлені не чіпає. Тому `valgrind` є листком, але `autoremove` його не видалить. Пакет, який поставили свідомо, майже завжди листок, бо людина встановлює кінцеву програму, а залежності йдуть від програм до бібліотек, а не навпаки.

### 5. Depends, lintian і libc6

Моє `Depends` — `libc6 (>= 2.38)`. Мінімальну версію libc6 вибрав `dpkg-shlibdeps`: він бере найвищу версію символів glibc зі всіх бінарників пакета. У `pkgaudit` це `__isoc23_sscanf` і `__isoc23_strtol` з `GLIBC_2.38`, а `vercmp` користується лише символами до `GLIBC_2.34` (`__libc_start_main`), тож вимогу задає `pkgaudit`.

```
$ objdump -T build/root/usr/bin/pkgaudit | grep GLIBC_2.3
(GLIBC_2.3.4) __snprintf_chk
(GLIBC_2.34)  __libc_start_main
(GLIBC_2.38)  __isoc23_sscanf
(GLIBC_2.38)  __isoc23_strtol
(GLIBC_2.3.4) __printf_chk
(GLIBC_2.3.4) __fprintf_chk
(GLIBC_2.3)   __ctype_b_loc
(GLIBC_2.3.4) __sprintf_chk
```

Для `vercmp` у виводі немає жодного символу `GLIBC_2.38`, найвищий — `GLIBC_2.34`.

Коли я замінила `#define _GNU_SOURCE` на `#define _POSIX_C_SOURCE 200809L`, символи `__isoc23_*` зникли, і `Depends` став `libc6 (>= 2.34)`. Макрос `_GNU_SOURCE` вмикає в заголовках glibc розширені можливості, зокрема поведінку C23 для `strtol` і `sscanf`, і ці виклики перенаправляються на нові символи `__isoc23_*`. З `_POSIX_C_SOURCE` лишаються старі символи. Висновок: мінімальну версію бібліотеки задає не автор пакета, а версії символів, які реально потрапили в бінарник. Після повернення файла (`git checkout pkgaudit.c`) `Depends` знову `libc6 (>= 2.38)`.

Lintian на каркасі знайшов 5 помилок і 6 попереджень:

- `arch-independent-package-contains-binary-or-object` (двічі, для `pkgaudit` і `vercmp`): у каркасі `Architecture: all`, але в пакеті скомпільовані програми.
- `description-too-short` і `extended-description-is-empty`: опис залишався `TODO` без розгорнутої частини.
- `file-in-etc-not-marked-as-conffile`: `/etc/pkgaudit.conf` не було в `conffiles`, тож dpkg не стежив би за змінами адміністратора.
- Попередження `file-missing-in-md5sums` (`etc/pkgaudit.conf`) і `maintainer-script-empty` (`postrm`) зникли самі, коли я оголосила конфіг у `conffiles` і написала `postrm`.

У моєму пакеті лишилися тільки 4 попередження. `uses-dpkg-database-directly` означає, що `pkgaudit` читає `/var/lib/dpkg/status` напряму, хоча формат внутрішній, і Debian радить користуватися `dpkg-query`; тут я читаю файл свідомо, бо розбір формату — мета завдання. `no-manual-page` (двічі): для програм у `/usr/bin` немає сторінок man. `initial-upload-closes-no-bugs`: перший запис changelog не закриває звіту ITP.

### 6. Що відрізняє дві збірки без SOURCE_DATE_EPOCH

Без `SOURCE_DATE_EPOCH` два пакети з однакового коду мають різні хеші (`507e799ea7d52838` і `850169f13605c19e`), а з нею обидва дають `2ef8c4dd4d8c015d`.

`ar tv` для двох пакетів показує однакові розміри (`control.tar.xz` 1040 байтів, `data.tar.xz` 11 384 байти), а час лише з точністю до хвилини (`21:42`), тому різниці не видно. Я подивилася секунди: у заголовках ar час створення `debian-binary` — 1797284524 і 1797284534 (різниця 10 с), а `tar tvf --full-time` показує для `./etc/pkgaudit.conf` час 21:42:03 і 21:42:13. Отже, пакети відрізняються лише мітками часу, зашитими в архіви; вміст файлів однаковий, але хеш чутливий до кожного байта.

Дату беруть із changelog, бо вона є частиною вихідного коду пакета: її фіксує автор під час випуску версії, і вона однакова в будь-кого, хто збирає з тих самих джерел. Дата останнього коміту залежить від історії git (перебазування, cherry-pick), а в архіві з вихідними текстами її взагалі немає. Відтворюваність дозволяє незалежно зібрати пакет із відкритих джерел і порівняти хеш із опублікованим. У випадку xz шкідливий код був у скриптах збірки релізного архіву, а не в git, тому збірка з публічного git дала б інший результат, ніж пакет з підміненого архіву, і розбіжність змусила б шукати причину.

### 7. Packages, InRelease і ключі

У `Packages` порівняно з `DEBIAN/control` з'явилися поля `Filename` (де лежить `.deb`, щоб apt знав, що завантажувати), `Size` (розмір файла для перевірки повноти) і хеші `MD5sum`, `SHA1`, `SHA256`, `SHA512` (за ними apt перевіряє завантажений файл; MD5 і SHA1 застарілі, тому apt позначає їх `[weak]`). Решта полів — копія з `control`.

Підписано `InRelease`, а в ньому лежать хеші й розміри файлів `Packages` (922 байти) і `Packages.gz` (607 байтів). У `Packages` у свою чергу записано SHA-256 мого `.deb`: це `2ef8c4dd4d8c015d…`, тобто той самий хеш, що в таблиці 3.2 для збірки з `SOURCE_DATE_EPOCH`. Отже, ланцюг такий: ключ → підпис `InRelease` → хеш `Packages` → хеш `.deb`. Змінити будь-яку ланку, не зламавши попередню, неможливо.

`Signed-By` безпечніший за спільну в'язку `trusted.gpg`, бо ключ із `Signed-By` довіряється лише одному джерелу, а з `trusted.gpg` ключ довіряється для всіх репозиторіїв системи: ключ мого навчального репозиторію міг би підписати «пакет» від імені Ubuntu.

### 8. Оновлення, конфіг і видалення

Для оновлення я використала `apt install --only-upgrade lab09-pkgtools` з `-o Dpkg::Options::=--force-confold` замість `apt upgrade`, бо `apt upgrade` оновив би ще 153 пакети самої WSL. Наслідок для конфігурації той самий.

Після оновлення `ls /etc/pkgaudit.conf*` показав два файли: `/etc/pkgaudit.conf` (мій з `keep = vim`) і `/etc/pkgaudit.conf.dpkg-dist` (нова версія від пакета). Так вийшло, бо я змінила конфіг після встановлення, а пакет 1.1-1 приніс інший варіант. dpkg записав: «Modified (by you or by a script) since installation» і «Using current old file as you requested», тобто залишив мій файл, а новий поклав поруч. `diff` показав, що в моєму файлі `keep = openssh-server sudo` і `keep = vim`, а в `.dpkg-dist` один рядок `keep = openssh-server sudo lab09-pkgtools`. Без `--force-confold` dpkg спитав би інтерактивно, що робити (лишити, замінити, показати різницю). Якби я нічого не змінювала, конфіг мовчки замінився б новим, а `.dpkg-dist` не з'явився б.

`pkgaudit diff` після оновлення і встановлення `htop` дав:

```
+ htop 3.4.1-5build2
^ lab09-pkgtools 1.0-1 -> 1.1-1
summary added 1 removed 0 upgraded 1 downgraded 0
```

`htop` додаткових пакетів не приніс: apt планував встановити лише його (`Installing: 1`), бо всі потрібні бібліотеки вже були в системі, а рекомендовані пакети я вимкнула ключем `--no-install-recommends`. Пропозиція `lm-sensors` була лише з поля Suggests, а Suggests apt не встановлює.

Після `apt remove` пакет має стан `rc` (видалено, конфігурація лишилася): файли `/etc/pkgaudit.conf*` і каталог `/var/lib/pkgaudit` зі знімком на місці. Після `apt purge` зникло все: dpkg видалив `/etc/pkgaudit.conf` разом з `.dpkg-dist`, а мій `postrm` під час `purge` видалив `/var/lib/pkgaudit`. Каталог створив `pkgaudit snapshot`, а не dpkg, тому dpkg про нього не знає, і прибирати його мусить скрипт.

### 9. Три підробки

1. **InRelease.** У підписаному файлі я змінила рядок `Suite: lab09` на `lab10`. apt відповів `BADSIG 54AFC4B6AAA540B7 Lab09 repo (Shetilova) …` і лишив старі індекси (`The repository is not updated and the previous index files will be used`). Виявив підпис у самому `InRelease`.
2. **Packages.** Я підвищила версію в `Packages` до `9.9-1` і перегенерувала `Packages.gz`. Звичайний `apt update` цього б не помітив, бо бачить той самий `InRelease` і не завантажує `Packages` знову, тому я використала чистий каталог списків (`-o Dir::State::Lists=/tmp/lists`). Результат: `Hash Sum mismatch` для `Packages` і `Packages.gz` (очікуваний SHA-256 `92d38edf…`, отриманий `3e8424ac…`, розмір 803 проти 805 байтів). Виявив хеш `Packages`, записаний у підписаному `InRelease`.
3. **.deb.** До `.deb` у `pool/` я дописала один байт `X`. Результат: `Hash Sum mismatch` (очікувано 12692 байти й SHA-256 `5d83dd56…`, отримано 12693 байти й `931dc076…`) і `Unable to fetch some archives`. Виявили `Size` і SHA-256 з `Packages`.

Після повернення копій з `/tmp/repo-backup` `apt update` пройшов без помилок.

Ланцюг не захищає від повторного видання старого, але чесно підписаного `InRelease`: підпис справжній, і перевірка пройде. У моєму `InRelease` є поля `Date`, `Label`, `Origin`, `Suite`, але немає `Valid-Until`, тож строку придатності немає. Він не захищає й від компрометації самого ключа, і від шкідливого пакета, підписаного справжнім ключем.

Якби мій секретний ключ потрапив у pull request, його треба було б вважати скомпрометованим: будь-хто зміг би підписати пакет від мого імені. Потрібно було б відкликати ключ (сертифікат відкликання лежить у `~/.gnupg/openpgp-revocs.d/`), створити новий і перевипустити репозиторій. Видалення файла з історії git не скасовує витоку. У мій коміт ключі не потрапили: вони лежать у `~/.gnupg`, а репозиторій — у `/srv/lab09-repo`.

### 10. RPM проти deb

У `.deb` залежність записано одним полем `Depends: libc6 (>= 2.38)`: назва пакета й мінімальна версія. У `.rpm` команда `rpm -qp --requires` перелічила кожну потрібну можливість окремо:

```
config(lab09-pkgtools) = 1.0-1
libc.so.6()(64bit)
libc.so.6(GLIBC_2.14)(64bit)
libc.so.6(GLIBC_2.2.5)(64bit)
libc.so.6(GLIBC_2.3)(64bit)
libc.so.6(GLIBC_2.3.4)(64bit)
libc.so.6(GLIBC_2.34)(64bit)
libc.so.6(GLIBC_2.38)(64bit)
libc.so.6(GLIBC_2.4)(64bit)
rpmlib(LargeFiles) <= 4.12.0-1
rpmlib(PayloadIsZstd) <= 5.4.18-1
rtld(GNU_HASH)
```

Тобто RPM записує версію кожного використаного символу glibc окремо, а dpkg-shlibdeps підсумовує все до однієї вимоги `libc6 (>= 2.38)` за найвищою версією. Менеджер RPM (dnf) шукає пакет, у полі Provides якого є потрібна можливість, наприклад `libc.so.6(GLIBC_2.38)(64bit)`. apt шукає пакет за назвою `libc6` (або за віртуальною назвою з Provides) і перевіряє версію. Під час збірки `rpmbuild` створив два пакети, основний і `lab09-pkgtools-debuginfo`; наведені залежності належать основному. Помилка `can't create transaction lock on /var/lib/rpm/.rpm.lock` нешкідлива: в Ubuntu немає бази RPM, а дані команди все одно виведено.

Секції `.spec` відповідають моїм файлам так:

- `%prep` (`%autosetup`) розпаковує тарбол із джерелами; у Debian-збірці цього кроку немає, бо `Makefile` збирає прямо з робочого каталогу.
- `%build` (`%make_build vercmp pkgaudit`) відповідає цілям, що компілюють програми (`cc … vercmp.c debver.c`, `cc … pkgaudit.c debver.c`).
- `%install` (`%make_install`) відповідає цілі `install` із `DESTDIR=build/root`.
- `%files` відповідає вмісту `data.tar` (`/usr/bin/vercmp`, `/usr/bin/pkgaudit`, `/etc/pkgaudit.conf`, ліцензія).
- `%config(noreplace) %{_sysconfdir}/pkgaudit.conf` відповідає рядку `/etc/pkgaudit.conf` у `debian/conffiles`: якщо адміністратор змінив файл, RPM залишає його, а нову версію кладе поруч як `.rpmnew` (аналог `.dpkg-dist`). `rpm -qpc` показав той самий файл `/etc/pkgaudit.conf`.

## 5. Зведена таблиця результатів

| Показник | Значення |
| --- | --- |
| Система, ядро, gcc, dpkg, apt; де виконано ч. 4 | Ubuntu 26.04.1 LTS (WSL 2), 6.18.58.1-microsoft-standard-WSL2, gcc 15.2.0, dpkg 1.23.7, apt 3.2.2; частину 4 виконано в самій WSL 2 |
| lab09-test.py: результат | 14/14 |
| Пакетів / МіБ / листків на вашій системі | 801 / 2244,4 / 11 |
| Depends вашого пакета; розмір .deb і Installed-Size | `libc6 (>= 2.38)`; 12 612 байтів (1.0-1; 1.1-1 — 12 692 байти), Installed-Size 58 КіБ |
| lintian: каркас / ваша версія | 5 помилок і 6 попереджень / 0 помилок і 4 попередження |
| Хеші двох збірок з SOURCE_DATE_EPOCH і без нього (збігаються?) | з ним: 2ef8c4dd4d8c015d і 2ef8c4dd4d8c015d (так); без нього: 507e799ea7d52838 і 850169f13605c19e (ні) |
| pkgaudit diff після оновлення: рядки й підсумок | `+ htop 3.4.1-5build2`, `^ lab09-pkgtools 1.0-1 -> 1.1-1`; added 1 removed 0 upgraded 1 downgraded 0 |
| Повідомлення apt для трьох підробок | `BADSIG 54AFC4B6AAA540B7`; `Hash Sum mismatch` (Packages, Packages.gz); `Hash Sum mismatch` і `Unable to fetch some archives` (.deb) |
| rpm -qp --requires: рядки з GLIBC | GLIBC_2.14, 2.2.5, 2.3, 2.3.4, 2.34, 2.38, 2.4 |

## 6. Фрагменти виводу

### 6.1. Пакет: dpkg-deb -I і lintian

Каркас:

```
 Package: lab09-pkgtools
 Version: 1.0-1
 Architecture: all
 Maintainer: Ім'я Прізвище <you@example.org>
 Installed-Size: 54
 Depends: libc6
 Section: admin
 Priority: optional
 Description: TODO
```

```
E: lab09-pkgtools: arch-independent-package-contains-binary-or-object [usr/bin/pkgaudit]
E: lab09-pkgtools: arch-independent-package-contains-binary-or-object [usr/bin/vercmp]
E: lab09-pkgtools: description-too-short TODO
E: lab09-pkgtools: extended-description-is-empty
E: lab09-pkgtools: file-in-etc-not-marked-as-conffile [etc/pkgaudit.conf]
W: lab09-pkgtools: file-missing-in-md5sums etc/pkgaudit.conf [md5sums]
W: lab09-pkgtools: initial-upload-closes-no-bugs [usr/share/doc/lab09-pkgtools/changelog.Debian.gz:1]
W: lab09-pkgtools: maintainer-script-empty [postrm]
W: lab09-pkgtools: no-manual-page [usr/bin/pkgaudit]
W: lab09-pkgtools: no-manual-page [usr/bin/vercmp]
W: lab09-pkgtools: uses-dpkg-database-directly [usr/bin/pkgaudit]
```

Моя версія (1.0-1):

```
 Package: lab09-pkgtools
 Version: 1.0-1
 Architecture: amd64
 Maintainer: Anna Shetilova <anna.shetilova@student.karazin.ua>
 Installed-Size: 58
 Depends: libc6 (>= 2.38)
 Section: admin
 Priority: optional
 Description: compare Debian versions and audit installed packages
  vercmp compares package versions with the same rules as
  dpkg --compare-versions: epoch, upstream version, revision and tilde.
  .
  pkgaudit reads the dpkg database and shows how much space packages take,
  what they depend on, which packages are leaves and what has changed
  since a saved snapshot.
```

```
W: lab09-pkgtools: initial-upload-closes-no-bugs [usr/share/doc/lab09-pkgtools/changelog.Debian.gz:1]
W: lab09-pkgtools: no-manual-page [usr/bin/pkgaudit]
W: lab09-pkgtools: no-manual-page [usr/bin/vercmp]
W: lab09-pkgtools: uses-dpkg-database-directly [usr/bin/pkgaudit]
```

### 6.2. Підписаний репозиторій

Ключ: `84F1074A444946272F177B7E54AFC4B6AAA540B7` (ed25519, `Lab09 repo (Shetilova)`).

```
$ LAB09_KEY=$KEY repo/publish.sh /srv/lab09-repo lab09-pkgtools_1.0-1_*.deb
published 1 package(s) in /srv/lab09-repo, key 84F1074A444946272F177B7E54AFC4B6AAA540B7

$ ls /srv/lab09-repo
InRelease  Packages  Packages.gz  Release  lab09-repo.gpg  pool

$ apt policy lab09-pkgtools
lab09-pkgtools:
  Installed: (none)
  Candidate: 1.0-1
  Version table:
     1.0-1 500
        500 file:/srv/lab09-repo ./ Packages
```

Після `sudo apt install lab09-pkgtools`:

```
Setting up lab09-pkgtools (1.0-1) ...
$ dpkg --verify lab09-pkgtools; echo $?
0
$ pkgaudit leaves | tail -3
leaf       13 linux-tools-generic 7.0.0-44.44
leaves 12
leaves_kib 96049
$ sudo pkgaudit snapshot
snapshot 802 /var/lib/pkgaudit/snapshot
```

### 6.3. Оновлення до 1.1-1

```
$ apt list --upgradable 2>/dev/null | grep lab09
lab09-pkgtools/lab09 1.1-1 amd64 [upgradable from: 1.0-1]

Unpacking lab09-pkgtools (1.1-1) over (1.0-1) ...
Setting up lab09-pkgtools (1.1-1) ...

Configuration file '/etc/pkgaudit.conf'
 ==> Modified (by you or by a script) since installation.
 ==> Package distributor has shipped an updated version.
 ==> Using current old file as you requested.

$ ls /etc/pkgaudit.conf*
/etc/pkgaudit.conf  /etc/pkgaudit.conf.dpkg-dist
$ diff /etc/pkgaudit.conf /etc/pkgaudit.conf.dpkg-dist
12,13c12
< keep = openssh-server sudo
< keep = vim
---
> keep = openssh-server sudo lab09-pkgtools

$ pkgaudit diff
+ htop 3.4.1-5build2
^ lab09-pkgtools 1.0-1 -> 1.1-1
summary added 1 removed 0 upgraded 1 downgraded 0
```

### 6.4. Три підробки

```
1. InRelease:
Err:1 file:/srv/lab09-repo ./ InRelease
  The following signatures were invalid: BADSIG 54AFC4B6AAA540B7 Lab09 repo (Shetilova) <anna.shetilova@student.karazin.ua>

2. Packages (чистий каталог списків):
Err:2 file:/srv/lab09-repo ./ Packages
  Hash Sum mismatch
   - Filesize:803 [weak]
   - SHA256:92d38edf037dd7fc088500fe721eda01b2f418ec5fb28f889c32b3e3174dc76b
  Hashes of received file:
   - SHA256:3e8424ac52e7d2dede9f5a5fecd6d9cb1ca01c586e56e8fc4479dc6ce7ecd947
   - Filesize:805 [weak]
Error: Failed to fetch file:/srv/lab09-repo/./Packages.gz  Hash Sum mismatch

3. .deb (дописано один байт):
Err:1 file:/srv/lab09-repo ./ lab09-pkgtools 1.1-1
  Hash Sum mismatch
   - Filesize:12692 [weak]
  Hashes of received file:
   - Filesize:12693 [weak]
Error: Unable to fetch some archives, maybe run apt update or try with --fix-missing?
```

### 6.5. Видалення

```
$ sudo apt remove lab09-pkgtools
$ dpkg -l lab09-pkgtools | tail -1
rc  lab09-pkgtools 1.1-1        amd64        compare Debian versions and audit installed packages
$ ls /etc/pkgaudit.conf* /var/lib/pkgaudit
/etc/pkgaudit.conf  /etc/pkgaudit.conf.dpkg-dist

/var/lib/pkgaudit:
snapshot

$ sudo apt purge lab09-pkgtools
$ ls /etc/pkgaudit.conf* /var/lib/pkgaudit
ls: cannot access '/etc/pkgaudit.conf*': No such file or directory
ls: cannot access '/var/lib/pkgaudit': No such file or directory
```

## 7. Висновки

Я реалізувала алгоритм, яким dpkg вирішує, яка версія новіша, і перевірила його тестом на чотирьохстах випадкових парах версій. Я розібрала базу dpkg, поля залежностей з альтернативами й віртуальними пакетами, знайшла у своїй системі пакети, від яких ніщо не залежить, і зібрала з каталогу `debian/` пакет `lab09-pkgtools`. Дослід показав, що кожен крок збірки виконує окремий інструмент, що мінімальну версію libc6 визначають версії символів у бінарниках, а однакові байти двох збірок не з'являються самі: хеш збігається лише з `SOURCE_DATE_EPOCH`. Потім я опублікувала пакет у підписаному репозиторії, оновила його, не втративши змін адміністратора в конфігу, і переконалася, що зміна одного байта в `InRelease`, `Packages` чи `.deb` не проходить непоміченою.

Щоб поширити власну утиліту на 50 серверів кафедри, я б створила внутрішній apt-репозиторій, як у частині 4. Секретний ключ лишався б тільки на збірній машині, а на серверах стояв би відкритий ключ у `/etc/apt/keyrings` з `Signed-By` лише для цього джерела. Пакет збирала б відтворювано (`SOURCE_DATE_EPOCH` з changelog), щоб будь-хто міг перевірити хеш, конфігурацію оголосила б у `conffiles`, щоб оновлення не затирали налаштування, а `postrm` видаляв би дані лише під час `purge`. Репозиторій підписувала б із полем `Valid-Until`, бо мій `InRelease` його не має і не захищає від повторного видання старого підписаного індексу. Щоб переконатися, що на серверах не з'явилося нічого зайвого, перед розгортанням я б робила `pkgaudit snapshot`, а після — `pkgaudit diff`: там мають бути тільки мій пакет і очікувані залежності (як `+ htop` і `^ lab09-pkgtools` у моєму досліді). Цілісність файлів встановленого пакета перевіряла б командою `dpkg --verify lab09-pkgtools`, а джерело й версію — `apt policy lab09-pkgtools`.

## 8. Використання ШІ

Під час цієї роботи я користувалася асистентом Claude (Anthropic, чат на claude.ai) 14 і 15 грудня 2026 року.

**Що зробив асистент:**
- розібрав умову й порядок частин роботи, пояснив, що робить кожна функція;
- написав код для TODO 1–4 (`debver_parse`, `debver_part_cmp`, `parse_deps`, `mark_used`) і файли `debian/control`, `debian/conffiles`, `debian/postrm`;
- підготував послідовність команд для вимірювань, репозиторію, підробок і RPM;

**Що зробила я:**
- виконала всі команди у WSL 2: зібрала пакет, створила ключ, опублікувала й підписала репозиторій, провела три підробки, оновила й видалила пакет, зібрала RPM;
- прогнала `lab09-test.py` і переглянула виводи `lintian`, `objdump` та `apt`;
- закомітила роботу в гілку `lab09-shetilova` і прибрала систему після роботи (`purge htop`, видалила `lab09.sources` і ключ).
