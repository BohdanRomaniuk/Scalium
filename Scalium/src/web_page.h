#pragma once

#include <Arduino.h>

// The whole web interface: one page, no external files, so it also works on the setup
// network where there is no internet. It talks to the API in web.cpp.
static const char kWebPage[] PROGMEM = R"HTML(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<link rel="icon" href="data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 64 64'%3E%3Cg fill='none' stroke-width='7' stroke-linecap='round'%3E%3Cpath d='M23 14A9 9 0 0 0 23 32M41 32A9 9 0 0 1 41 50' stroke='%2321703f'/%3E%3Cpath d='M14 50H41M23 32H41M23 14H50' stroke='%2331c469'/%3E%3C/g%3E%3C/svg%3E">
<title>Scalium</title>
<style>
:root{--bg:#0f1412;--card:#161d1a;--line:#26332d;--field:#1d2622;--text:#e8f0ec;--dim:#93a39b;--accent:#31c469;--bad:#ff7a6b}
*{box-sizing:border-box}
body{margin:0;background:var(--bg);color:var(--text);font:16px/1.45 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif}
main{max-width:560px;margin:0 auto;padding:16px}
h1{font-size:24px;margin:8px 0 0;color:var(--text);font-weight:600;letter-spacing:-.02em;display:flex;align-items:center;gap:10px}
.mark{flex:none}
header{display:flex;align-items:center;flex-wrap:wrap;gap:4px 16px;margin:8px 0 6px}
header h1{margin:0}
header #sub{margin:6px 0 0}
#where{margin-left:auto;display:flex;flex-direction:column;align-items:flex-end;gap:2px;font-size:14px;color:var(--dim)}
#where div{display:flex;gap:14px}
#where span{display:flex;align-items:center;gap:5px;white-space:nowrap}
#where b{font-weight:400}
.ico{width:16px;height:16px;flex:none;fill:none;stroke:var(--accent);stroke-width:1.8;stroke-linecap:round;stroke-linejoin:round}
.mark .tread{stroke:var(--accent);transform-box:fill-box;transform-origin:center;animation:tread 4s cubic-bezier(.2,.7,.2,1) infinite both}
.mark .t2{animation-delay:.25s} .mark .t3{animation-delay:.5s}
@keyframes tread{0%{transform:scaleX(0);opacity:0}15%,70%{transform:scaleX(1);opacity:1}85%,100%{transform:scaleX(0);opacity:0}}
@media (prefers-reduced-motion:reduce){.mark .tread{animation:none}}
h2{font-size:13px;letter-spacing:.08em;text-transform:uppercase;color:var(--dim);margin:0 0 12px;font-weight:600}
section{background:var(--card);border:1px solid var(--line);border-radius:14px;padding:16px;margin:14px 0}
p{margin:6px 0}
.dim{color:var(--dim);font-size:14px}
.big{font-size:18px}
.bad{color:var(--bad)}
#stairs{display:flex;gap:3px;margin:14px 0 4px}
#stairs i{flex:1;height:26px;border-radius:4px;background:var(--field);transition:background .3s}
#stairs i.on{background:var(--accent)}
.ends{display:flex;justify-content:space-between;font-size:13px;color:var(--dim)}
.dot{display:inline-block;width:9px;height:9px;border-radius:50%;background:#3d4a44;margin-right:6px}
.dot.on{background:var(--accent)}
.dot.bad{background:var(--bad)}
.ev{display:flex;gap:10px;font-size:14px;margin:5px 0}
.ev time{color:var(--dim);white-space:nowrap;font-variant-numeric:tabular-nums}
label{display:flex;flex-wrap:wrap;align-items:center;justify-content:space-between;gap:6px 12px;margin:10px 0}
label span{flex:1}
label small{color:var(--dim)}
.unit{min-width:36px}
input,select,button{font:inherit;color:var(--text);background:var(--field);border:1px solid var(--line);border-radius:9px;padding:8px 10px}
input[type=number]{width:100px}
input[type=time]{width:120px;color-scheme:dark}
input:disabled{opacity:.6}
input.wide,input[type=text],input[type=password]{width:130px}
input[type=range]{width:150px;padding:0;accent-color:var(--accent)}
input[type=checkbox]{width:22px;height:22px;accent-color:var(--accent)}
select{max-width:100%}
button{cursor:pointer;background:#1b3a2a;border-color:#2e6b4a}
button:active{background:#245a3d}
.row{display:flex;gap:10px;flex-wrap:wrap}
#toast{position:fixed;left:50%;bottom:18px;transform:translateX(-50%);background:#1b3a2a;border:1px solid #2e6b4a;border-radius:10px;padding:8px 16px;opacity:0;transition:opacity .25s;pointer-events:none}
#toast.show{opacity:1}
#lang{display:flex;gap:4px}
#lang button{padding:2px 9px;font-size:13px;background:transparent;border-color:var(--line);color:var(--dim)}
#lang button.on{background:#1b3a2a;border-color:#2e6b4a;color:var(--text)}
[hidden]{display:none!important}
</style>
</head>
<body>
<main>
<header>
<div>
<h1><svg class="mark" viewBox="0 0 64 64" width="32" height="32" aria-hidden="true">
<g fill="none" stroke-width="7" stroke-linecap="round">
<path d="M23 14A9 9 0 0 0 23 32M41 32A9 9 0 0 1 41 50" stroke="#21703f"/>
<path class="tread t1" d="M14 50H41"/>
<path class="tread t2" d="M23 32H41"/>
<path class="tread t3" d="M23 14H50"/>
</g>
</svg>scalium</h1>
<p class="dim" id="sub" data-t>Staircase lighting</p>
</div>
<div id="where">
<div id="lang" role="group" aria-label="Language" data-tt title="Language"><button data-lang="en" onclick="setLanguage('en')">EN</button><button data-lang="uk" onclick="setLanguage('uk')">UA</button></div>
<span title="Location of the stairs" data-tt><svg class="ico" viewBox="0 0 24 24" aria-hidden="true"><path d="M12 21s-6.5-5.6-6.5-10.5a6.5 6.5 0 0 1 13 0C18.5 15.4 12 21 12 21z"/><circle cx="12" cy="10.5" r="2.3"/></svg><b id="place"></b></span>
<div>
<span title="Sunrise" id="riseBox" data-tt hidden><svg class="ico" viewBox="0 0 24 24" aria-hidden="true"><path d="M3 20h18M7 20a5 5 0 0 1 10 0M12 3v7M9 6l3-3 3 3M3.5 15.5l1.6.8M20.5 15.5l-1.6.8"/></svg><b id="sunrise"></b></span>
<span title="Sunset" id="setBox" data-tt hidden><svg class="ico" viewBox="0 0 24 24" aria-hidden="true"><path d="M3 20h18M7 20a5 5 0 0 1 10 0M12 3v7M9 7l3 3 3-3M3.5 15.5l1.6.8M20.5 15.5l-1.6.8"/></svg><b id="sunset"></b></span>
</div>
</div>
</header>

<section id="wifiFirst" hidden>
<h2 data-t>Connect to your Wi-Fi</h2>
<p data-t>The controller needs your home Wi-Fi to know the time, and with it sunrise and sunset. Until then it lights the stairs at any hour.</p>
</section>

<section>
<h2 data-t>Now</h2>
<p class="big" id="state" data-t>Connecting...</p>
<p id="night" class="dim"></p>
<div id="stairs"></div>
<div class="ends"><span data-t>first step</span><span data-t>last step</span></div>
<p id="s0"></p>
<p id="s1"></p>
<p id="s2" hidden></p>
<p class="dim" id="power"></p>
</section>

<section>
<h2 data-t>Light</h2>
<div id="light"></div>
</section>

<section>
<h2 data-t>Walking</h2>
<div id="walk"></div>
</section>

<section>
<h2 data-t>Under the stairs</h2>
<div id="under"></div>
<p class="dim" data-t>A third motion sensor, watching the space under the stairs. When it sees somebody, the top steps light up, at the same hours as the stairs react to walking. They go dark once it has seen nobody for the time set here.</p>
</section>

<section>
<h2 data-t>Christmas</h2>
<div id="xmas"></div>
<p class="dim" id="xmasNote"></p>
</section>

<section>
<h2 data-t>Night</h2>
<div id="sun"></div>
<p class="dim" data-t>Lviv is 49.84, 24.03. A negative number of minutes means before instead of after.</p>
</section>

<section>
<h2 data-t>Try it</h2>
<p class="dim" data-t>Each button acts as if that sensor had just seen someone. Press one, then the other, to play a whole walk. Works by day as well.</p>
<div class="row">
<button data-t onclick="trigger('first')">Sensor at the first step</button>
<button data-t onclick="trigger('last')">Sensor at the last step</button>
<button data-t id="tryUnder" onclick="trigger('under')" hidden>Sensor under the stairs</button>
</div>
</section>

<section>
<h2 data-t>What happened</h2>
<p class="dim" id="noEvents" data-t>Nothing yet. Walk the stairs, or press a button above.</p>
<div id="events"></div>
<p class="dim" data-t>What the sensors reported and what was decided, newest first. Worth a look after a walk that did not go as expected.</p>
</section>

<section>
<h2 data-t>Wiring and power</h2>
<div id="wiring"></div>
<p class="dim" data-t>The GPIO number each wire is connected to, as printed on the board: D19 is GPIO 19, RX2 is 16, TX2 is 17. Sensors move to a new pin at once; for a new LED strip pin the controller restarts by itself. Pins 34, 35, 36 (VP) and 39 (VN) have no pull-down: a sensor there must stay connected. Pins the board needs for starting up, for its flash memory and for the USB cable are not offered.</p>
<p class="dim" data-t>Power supply: what the 5 V supply may deliver to the strip and the controller together. Whenever a picture would need more, it is dimmed to stay within this, counting 55 mA for an LED at full white. Set it to the supply's rating, or lower to keep it cool; a higher number than the supply and its wires can carry makes it overheat or the controller restart.</p>
</section>

<section id="wifi">
<h2 data-t>Wi-Fi</h2>
<p id="wifiState" class="dim"></p>
<label><span data-t>Network</span><select id="wifiList" onchange="$('wifiName').value=this.value"><option value="" data-t>Press "Search" for a list</option></select></label>
<label><span data-t>Network name</span><input id="wifiName" type="text" maxlength="32" autocapitalize="off" autocomplete="off"></label>
<label><span data-t>Password</span><input id="wifiPass" type="password" maxlength="63" autocomplete="off"></label>
<div class="row"><button data-t onclick="saveWifi()">Save and connect</button><button data-t onclick="scan()">Search</button></div>
</section>

<section>
<h2 data-t>System</h2>
<p class="dim" id="sys"></p>
<label><span><span data-t>New firmware</span> <small>(Scalium_&hellip;.bin)</small></span><input id="fw" type="file" accept=".bin" style="width:170px"></label>
<div class="row"><button data-t onclick="update()">Install firmware</button><button data-t onclick="restart()">Restart</button></div>
</section>
</main>
<div id="toast"></div>

<script>
const $ = id => document.getElementById(id);
const HEAD = {'X-Requested-With': 'scalium'};

// ---- language ----
// The page is written in English. UK translates every English text to Ukrainian; a text
// missing from it is shown in English. {0}, {1}... stand for numbers and names filled in,
// and {P0:a|b|c} picks the Ukrainian plural form for the number {0}: one, a few, many.
const UK = {
  // header and sections
  'Staircase lighting': 'Підсвічування сходів',
  'Location of the stairs': 'Розташування сходів',
  'Sunrise': 'Схід сонця',
  'Sunset': 'Захід сонця',
  'Language': 'Мова',
  'Connect to your Wi-Fi': 'Підключіть контролер до Wi-Fi',
  'The controller needs your home Wi-Fi to know the time, and with it sunrise and sunset. Until then it lights the stairs at any hour.':
    'Контролеру потрібна домашня мережа Wi-Fi, щоб знати точний час, а з ним — схід і захід сонця. Доти він вмикає підсвічування в будь-яку годину.',
  'Now': 'Зараз',
  'Connecting...': 'З’єднання…',
  'first step': 'перша сходинка',
  'last step': 'остання сходинка',
  'Light': 'Світло',
  'Walking': 'Рух сходами',
  'Under the stairs': 'Під сходами',
  'A third motion sensor, watching the space under the stairs. When it sees somebody, the top steps light up, at the same hours as the stairs react to walking. They go dark once it has seen nobody for the time set here.':
    'Третій датчик руху стежить за простором під сходами. Коли він когось помічає, вмикаються верхні сходинки — у ті самі години, коли сходи реагують на рух. Вони гаснуть, щойно датчик нікого не бачить упродовж заданого тут часу.',
  'Christmas': 'Різдво',
  'Night': 'Ніч',
  'Lviv is 49.84, 24.03. A negative number of minutes means before instead of after.':
    'Координати Львова: 49.84, 24.03. Від’ємна кількість хвилин означає «раніше» замість «пізніше».',
  'Try it': 'Перевірка',
  'Each button acts as if that sensor had just seen someone. Press one, then the other, to play a whole walk. Works by day as well.':
    'Кожна кнопка діє так, ніби відповідний датчик щойно когось помітив. Натисніть одну, а потім іншу, щоб відтворити весь прохід. Працює й удень.',
  'What happened': 'Журнал подій',
  'Nothing yet. Walk the stairs, or press a button above.': 'Поки що нічого. Пройдіть сходами або натисніть кнопку вище.',
  'What the sensors reported and what was decided, newest first. Worth a look after a walk that did not go as expected.':
    'Що повідомили датчики і яке рішення ухвалив контролер, найновіші події зверху. Варто переглянути, якщо прохід відбувся не так, як очікувалося.',
  'Wiring and power': 'Підключення та живлення',
  'The GPIO number each wire is connected to, as printed on the board: D19 is GPIO 19, RX2 is 16, TX2 is 17. Sensors move to a new pin at once; for a new LED strip pin the controller restarts by itself. Pins 34, 35, 36 (VP) and 39 (VN) have no pull-down: a sensor there must stay connected. Pins the board needs for starting up, for its flash memory and for the USB cable are not offered.':
    'Номер GPIO, до якого під’єднано кожен провід, як позначено на платі: D19 — це GPIO 19, RX2 — 16, TX2 — 17. Датчики переходять на новий пін одразу; після зміни піна світлодіодної стрічки контролер перезапускається автоматично. Піни 34, 35, 36 (VP) і 39 (VN) не мають внутрішньої підтяжки до землі, тож датчик на них має бути під’єднаний постійно. Піни, потрібні платі для запуску, флеш-пам’яті та USB-кабелю, не пропонуються.',
  'Power supply: what the 5 V supply may deliver to the strip and the controller together. Whenever a picture would need more, it is dimmed to stay within this, counting 55 mA for an LED at full white. Set it to the supply\'s rating, or lower to keep it cool; a higher number than the supply and its wires can carry makes it overheat or the controller restart.':
    'Блок живлення: струм, який блок живлення 5 В може віддати стрічці й контролеру разом. Якщо зображенню потрібно більше, яскравість зменшується, щоб не перевищити цю межу, з розрахунку 55 мА на світлодіод при повному білому. Вкажіть номінальний струм блока живлення або менше, щоб він менше нагрівався; значення, більше за те, що витримують блок живлення та проводи, призведе до перегріву або перезапуску контролера.',
  'Network': 'Мережа',
  'Press "Search" for a list': 'Натисніть «Пошук», щоб побачити список',
  'Network name': 'Назва мережі',
  'Password': 'Пароль',
  'Save and connect': 'Зберегти й підключитися',
  'Search': 'Пошук',
  'System': 'Система',
  'New firmware': 'Нова прошивка',
  'Install firmware': 'Встановити прошивку',
  'Restart': 'Перезапустити',

  // settings
  'React': 'Реагувати',
  'To movement, at night': 'На рух, уночі',
  'To movement, day and night': 'На рух, удень і вночі',
  'Always on': 'Завжди ввімкнено',
  'Off': 'Вимкнено',
  'Look': 'Ефект',
  'A different look on every walk': 'Інший ефект на кожен прохід',
  'Brightness': 'Яскравість',
  'Warmth of "Warm white"': 'Теплота ефекту «Теплий білий»',
  'Lighting up, per step': 'Увімкнення, на сходинку',
  'Going dark, per step': 'Згасання, на сходинку',
  'Go dark when the walker reaches the far sensor': 'Гасити, коли людина дійде до дальнього датчика',
  'Wait after the far sensor': 'Затримка після дальнього датчика',
  'Go dark if nobody arrives within': 'Гасити, якщо ніхто не дійде за',
  'Fastest possible walk': 'Найшвидший можливий прохід',
  'Swap the two sensors': 'Поміняти датчики місцями',
  'Use the sensor under the stairs': 'Використовувати датчик під сходами',
  'Steps to light, from the top': 'Кількість сходинок згори',
  'Go dark after no movement there for': 'Гасити, якщо там немає руху протягом',
  'Christmas mode': 'Різдвяний режим',
  'Start at sunset': 'Починати із заходом сонця',
  'Every day from': 'Щодня з',
  'Until': 'До',
  'Next look every': 'Зміна ефекту кожні',
  'Latitude': 'Широта',
  'Longitude': 'Довгота',
  'Night starts after sunset by': 'Ніч починається після заходу сонця через',
  'Night ends after sunrise by': 'Ніч закінчується після сходу сонця через',
  'LED strip data': 'Дані світлодіодної стрічки',
  'Sensor at the first step': 'Датчик біля першої сходинки',
  'Sensor at the last step': 'Датчик біля останньої сходинки',
  'Sensor under the stairs': 'Датчик під сходами',
  'Power supply': 'Блок живлення',
  'ms': 'мс', 's': 'с', 'min': 'хв', 'steps': 'сходинок', 'mA': 'мА',
  'Every day between these two times (local time) all steps are lit with the Christmas looks, one after another: {0}. Walking makes no difference then; outside these hours the stairs work as usual. The same two times mean all day. With "Start at sunset" they begin at the real sunset of each day, the one in the header (the night shifts below do not move it).':
    'Щодня між цими двома моментами (за місцевим часом) усі сходинки світяться різдвяними ефектами по черзі: {0}. У цей час рух не має значення; поза цими годинами сходи працюють як зазвичай. Однаковий час початку й кінця означає «увесь день». З опцією «Починати із заходом сонця» різдвяні години починаються з фактичного заходу сонця кожного дня — того, що вказано вгорі сторінки (зсуви ночі нижче на нього не впливають).',

  // looks
  'Warm white': 'Теплий білий', 'Candlelight': 'Світло свічки', 'Embers': 'Жарини', 'Golden tide': 'Золотий приплив',
  'Lava': 'Лава', 'Honey': 'Мед', 'Warm mist': 'Теплий серпанок', 'Blend wave': 'Хвиля відтінків',
  'Emerald': 'Смарагд', 'Party': 'Свято', 'Rainbow': 'Веселка', 'Dusk': 'Сутінки', 'Landscape': 'Пейзаж',
  'Two sines': 'Дві синусоїди', 'Pink splash': 'Рожевий сплеск', 'Lagoon': 'Лагуна', 'Fairy lights': 'Гірлянда',
  'Aurora': 'Полярне сяйво', 'Frost': 'Іній',

  // now
  'Christmas mode: {0}': 'Різдвяний режим: {0}',
  'Switched off': 'Вимкнено',
  'Christmas hours are over: lights stay on until all is quiet': 'Різдвяні години скінчилися: світло горить, доки не стане тихо',
  'Both sensors fired close together: lights stay on until all is quiet': 'Обидва датчики спрацювали майже одночасно: світло горить, доки не стане тихо',
  'Someone on the stairs, walking from the first step to the last': 'Хтось іде сходами від першої сходинки до останньої',
  'Someone on the stairs, walking from the last step to the first': 'Хтось іде сходами від останньої сходинки до першої',
  '{0} people on the stairs, walking from the first step to the last': 'На сходах {0} {P0:людина|людини|людей}, рух від першої сходинки до останньої',
  '{0} people on the stairs, walking from the last step to the first': 'На сходах {0} {P0:людина|людини|людей}, рух від останньої сходинки до першої',
  'The walker has arrived, going dark in a moment': 'Людина дійшла, світло скоро згасне',
  'Going dark behind the walker': 'Світло гасне слідом за людиною',
  'Somebody under the stairs: the top steps are lit': 'Хтось під сходами: верхні сходинки світяться',
  'Fading out': 'Згасає',
  'Dark, waiting for movement': 'Темно, очікування руху',
  'N': 'пн. ш.', 'S': 'пд. ш.', 'E': 'сх. д.', 'W': 'зх. д.',
  'all day': 'увесь день',
  'from {0} to {1}': 'з {0} до {1}',
  'from sunset, {0}, to {1}': 'від заходу сонця ({0}) до {1}',
  ' Christmas mode {0}.': ' Різдвяний режим: {0}.',
  'Christmas hours, {0}: all steps lit, walking makes no difference.': 'Різдвяні години ({0}): усі сходинки світяться, рух не має значення.',
  'It is night: the stairs react to movement.': 'Зараз ніч: сходи реагують на рух.',
  ' Sunrise at {0}.': ' Схід сонця о {0}.',
  'It is day: the stairs rest.': 'Зараз день: сходи не реагують на рух.',
  ' They wake at sunset, {0}.': ' Вони ввімкнуться із заходом сонця, о {0}.',
  'Just started, waiting for the clock.': 'Щойно запущено, очікування точного часу.',
  'The clock is not set (no internet yet), so every hour counts as night.': 'Годинник не налаштовано (поки немає інтернету), тому кожна година вважається ніччю.',
  ' Christmas mode waits for the clock.': ' Різдвяний режим чекає на точний час.',
  'The stairs react to movement day and night.': 'Сходи реагують на рух удень і вночі.',
  'has not fired yet': 'ще не спрацьовував',
  'fired {0} s ago': 'спрацював {0} с тому',
  'fired {0} min ago': 'спрацював {0} хв тому',
  ', for {0} s': ', тривалість {0} с',
  'reports movement without a break (check the wiring and its time knob)': 'повідомляє про рух без перерви (перевірте проводку та регулятор часу датчика)',
  'sees movement': 'бачить рух',
  'quiet': 'тихо',
  'Drawing about {0} A of {1} A': 'Споживання близько {0} А з {1} А',
  '. Brightness is held at {0} %: all that the power supply can give to every step at once.': '. Яскравість обмежено до {0} %: це максимум, який блок живлення може дати всім сходинкам одночасно.',
  ' (dimmed a little to stay within the power supply)': ' (трохи приглушено, щоб не перевищити можливості блока живлення)',

  // what happened
  'Sensor at the first step fired': 'Спрацював датчик біля першої сходинки',
  'Sensor at the last step fired': 'Спрацював датчик біля останньої сходинки',
  ': lights on from there': ': світло вмикається від нього',
  'Movement ignored: the stairs were resting': 'Рух проігноровано: сходи не реагували на рух',
  'Movement ignored {0} times: the stairs were resting': 'Рух проігноровано {0} {P0:раз|рази|разів}: сходи не реагували на рух',
  ' again: now expecting {0} arrivals at the other end': ' знову: на іншому кінці тепер очікується {0} {P0:людина|людини|людей}',
  ' too soon to be the same person: lights stay on until all is quiet': ' надто швидко, щоб це була та сама людина: світло горить, доки не стане тихо',
  ': one arrived, {0} more expected': ': одна людина дійшла, очікується ще {0}',
  ': walker arrived, going dark shortly': ': людина дійшла, світло скоро згасне',
  ' again: the wait starts over': ' знову: очікування почалося спочатку',
  ' during the wait: lights stay on': ' під час очікування: світло залишається ввімкненим',
  ': nothing changes, waiting for quiet': ': нічого не змінюється, очікування тиші',
  'Going dark, starting at the first step': 'Згасання, починаючи з першої сходинки',
  'Going dark, starting at the last step': 'Згасання, починаючи з останньої сходинки',
  'No movement for a while: fading out': 'Деякий час немає руху: світло згасає',
  'Sensor under the stairs fired: the top steps light up': 'Спрацював датчик під сходами: вмикаються верхні сходинки',
  'Nobody under the stairs any more: the top steps go dark': 'Під сходами більше нікого: верхні сходинки гаснуть',
  'Christmas hours began: all steps lit, the looks change in turn': 'Почалися різдвяні години: усі сходинки світяться, ефекти змінюються по черзі',
  'Christmas hours are over': 'Різдвяні години скінчилися',

  // Wi-Fi and system
  'Connected to "{0}", signal {1} dBm, address {2}': 'Підключено до «{0}», сигнал {1} дБм, адреса {2}',
  'Not set up yet.': 'Ще не налаштовано.',
  'Has not managed to join "{0}". If the name or the password is not right, enter them again below.':
    'Не вдалося підключитися до «{0}». Якщо назва або пароль неправильні, введіть їх знову нижче.',
  'Trying to reach "{0}"...': 'Підключення до «{0}»…',
  'Saved. The controller restarts and joins "{0}". Join the same network with this phone, then open http://scalium.local. If the network "Scalium-Setup" shows up again within a minute, the name or the password was not right: join it and enter them again.':
    'Збережено. Контролер перезапуститься й підключиться до «{0}». Підключіть цей телефон до тієї ж мережі та відкрийте http://scalium.local. Якщо мережа «Scalium-Setup» знову з’явиться протягом хвилини, назва або пароль неправильні: підключіться до неї та введіть їх ще раз.',
  'No answer from the controller...': 'Контролер не відповідає…',
  'Searching...': 'Пошук…',
  'Choose a network': 'Виберіть мережу',
  'None found': 'Мереж не знайдено',
  'power-up': 'увімкнення живлення',
  'a restart': 'перезапуск',
  'a crash': 'збій',
  'a hang': 'зависання',
  'a drop in the supply voltage': 'просідання напруги живлення',
  'something unknown': 'невідома причина',
  '{0} h ': '{0} год ',
  'Version {0}, running for {1} min, {2} walks. Last started by {3}. Free memory {4} kB.':
    'Версія {0}, працює {1} хв, {2} {P2:прохід|проходи|проходів}. Причина останнього запуску: {3}. Вільна пам’ять: {4} КБ.',
  ' Its clock says {0} local time.': ' Годинник контролера показує {0} за місцевим часом.',

  // messages
  'Saved': 'Збережено',
  'Triggered': 'Спрацювання імітовано',
  'Saved. Restarting with the LED strip on GPIO {0}...': 'Збережено. Перезапуск зі стрічкою на GPIO {0}…',
  'Enter the network name': 'Введіть назву мережі',
  'A Wi-Fi password has at least 8 characters': 'Пароль Wi-Fi має містити щонайменше 8 символів',
  'Saved. Restarting and connecting...': 'Збережено. Перезапуск і підключення…',
  'Restarting...': 'Перезапуск…',
  'Choose the firmware file first': 'Спочатку виберіть файл прошивки',
  'Uploading {0} %': 'Завантаження {0} %',
  'Installed. Restarting...': 'Встановлено. Перезапуск…',
  'Update failed': 'Не вдалося оновити прошивку',
  'Upload failed': 'Не вдалося передати файл',
  'Error {0}': 'Помилка {0}',
  // ... and the controller's own answers
  'Changes are only accepted from the Scalium page.': 'Зміни приймаються лише зі сторінки Scalium.',
  'The network name must have 1 to 32 characters.': 'Назва мережі має містити від 1 до 32 символів.',
  'A Wi-Fi password has 8 to 63 characters.': 'Пароль Wi-Fi має містити від 8 до 63 символів.',
  'The firmware file did not arrive completely.': 'Файл прошивки надійшов не повністю.',
  'No firmware file in the request.': 'У запиті немає файлу прошивки.',
  'Could not start the update.': 'Не вдалося розпочати оновлення.',
  'Not understood: {0}': 'Незрозумілий параметр: {0}',
  'GPIO {0} cannot be used for {1}.': 'GPIO {0} не можна використати для {1}.',
  'GPIO {0} cannot be used for both {1} and {2}.': 'GPIO {0} не можна використати одночасно для {1} і для {2}.',
  'the LED strip': 'світлодіодної стрічки',
  'the sensor at the first step': 'датчика біля першої сходинки',
  'the sensor at the last step': 'датчика біля останньої сходинки',
  'the sensor under the stairs': 'датчика під сходами',
};

const LANGS = ['en', 'uk'];
let lang = localStorage.getItem('scaliumLang');
if (!LANGS.includes(lang)) lang = /^uk\b/i.test(navigator.language || '') ? 'uk' : 'en';
// Numbers, dates and times: Ukrainian, or British English (24-hour clock, day before month).
const locale = () => lang === 'uk' ? 'uk-UA' : 'en-GB';

// Ukrainian plural form of n: 0 one (1, 21...), 1 a few (2-4, 22-24...), 2 many.
function ukPlural(n) {
  n = Math.abs(n) % 100;
  const last = n % 10;
  if (n > 10 && n < 20) return 2;
  return last === 1 ? 0 : last >= 2 && last <= 4 ? 1 : 2;
}

function t(text, ...args) {
  let out = lang === 'uk' && UK[text] !== undefined ? UK[text] : text;
  out = out.replace(/\{P(\d):([^}]*)\}/g, (_, i, forms) => forms.split('|')[ukPlural(+args[i])]);
  return out.replace(/\{(\d)\}/g, (_, i) => args[i]);
}

// The controller answers in English; its messages are translated here.
function serverText(text) {
  let m = /^GPIO (\d+) cannot be used for both (.+) and (.+)\.$/.exec(text);
  if (m) return t('GPIO {0} cannot be used for both {1} and {2}.', m[1], t(m[2]), t(m[3]));
  m = /^GPIO (\d+) cannot be used for (.+)\.$/.exec(text);
  if (m) return t('GPIO {0} cannot be used for {1}.', m[1], t(m[2]));
  m = /^Not understood: (.*)$/.exec(text);
  if (m) return t('Not understood: {0}', m[1]);
  return t(text);
}

// One decimal, written the local way (2.5 or 2,5).
const decimal = x => x.toLocaleString(locale(), {minimumFractionDigits: 1, maximumFractionDigits: 1});

// Texts fixed in the page carry data-t (their text) or data-tt (their title); their English
// is kept the first time and translated from on every switch.
function setLanguage(next) {
  lang = next;
  localStorage.setItem('scaliumLang', lang);
  document.documentElement.lang = lang;
  for (const el of document.querySelectorAll('[data-t]')) {
    if (!el.dataset.t) el.dataset.t = el.textContent.trim();
    el.textContent = t(el.dataset.t);
  }
  for (const el of document.querySelectorAll('[data-tt]')) {
    if (!el.dataset.tt) el.dataset.tt = el.title;
    el.title = t(el.dataset.tt);
  }
  for (const b of document.querySelectorAll('#lang button')) b.className = b.dataset.lang === lang ? 'on' : '';
  if (lastSettings) buildSettings(lastSettings);
  eventsShown = '';
  if (lastStatus) showStatus(lastStatus);
}

// [section, key, label, kind, unit or options, step]
const FIELDS = [
  ['light', 'mode', 'React', 'select', ['To movement, at night', 'To movement, day and night', 'Always on', 'Off']],
  ['light', 'effect', 'Look', 'select', null],
  ['light', 'rotate', 'A different look on every walk', 'check'],
  ['light', 'brightness', 'Brightness', 'range', '%'],
  ['light', 'warmth', 'Warmth of "Warm white"', 'range', '%'],
  ['walk', 'onStepMs', 'Lighting up, per step', 'number', 'ms'],
  ['walk', 'offStepMs', 'Going dark, per step', 'number', 'ms'],
  ['walk', 'quickOff', 'Go dark when the walker reaches the far sensor', 'check'],
  ['walk', 'exitDelayMs', 'Wait after the far sensor', 'number', 'ms'],
  ['walk', 'idleTimeoutS', 'Go dark if nobody arrives within', 'number', 's'],
  ['walk', 'minTravMs', 'Fastest possible walk', 'number', 'ms'],
  ['walk', 'swapSensors', 'Swap the two sensors', 'check'],
  ['under', 'under', 'Use the sensor under the stairs', 'check'],
  ['under', 'underSteps', 'Steps to light, from the top', 'number', 'steps'],
  ['under', 'underTimeS', 'Go dark after no movement there for', 'number', 's'],
  ['xmas', 'xmas', 'Christmas mode', 'check'],
  ['xmas', 'xmasSunset', 'Start at sunset', 'check'],
  ['xmas', 'xmasStart', 'Every day from', 'time'],
  ['xmas', 'xmasEnd', 'Until', 'time'],
  ['xmas', 'xmasEveryS', 'Next look every', 'number', 's'],
  ['xmas', 'xmasBright', 'Brightness', 'range', '%'],
  ['sun', 'latE4', 'Latitude', 'degrees'],
  ['sun', 'lonE4', 'Longitude', 'degrees'],
  ['sun', 'sunsetShift', 'Night starts after sunset by', 'number', 'min'],
  ['sun', 'sunriseShift', 'Night ends after sunrise by', 'number', 'min'],
  ['wiring', 'pinLed', 'LED strip data', 'pin', 'ledPins'],
  ['wiring', 'pinFirst', 'Sensor at the first step', 'pin', 'sensorPins'],
  ['wiring', 'pinLast', 'Sensor at the last step', 'pin', 'sensorPins'],
  ['wiring', 'pinUnder', 'Sensor under the stairs', 'pin', 'sensorPins'],
  ['wiring', 'supplyMa', 'Power supply', 'number', 'mA', 100],
];

// Times of day are kept as minutes after midnight.
const hhmm = m => String(Math.floor(m / 60)).padStart(2, '0') + ':' + String(m % 60).padStart(2, '0');
const minutesOf = text => { const m = /^(\d\d):(\d\d)/.exec(text); return m ? +m[1] * 60 + +m[2] : NaN; };
let values = {}, lastSettings = null, lastStatus = null;  // as last received

let toastTimer;
function toast(text, bad) {
  const el = $('toast');
  el.textContent = text;
  el.className = 'show' + (bad ? ' bad' : '');
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => el.className = '', bad ? 5000 : 1500);
}

async function call(path, body) {
  const options = body === undefined ? {} :
    {method: 'POST', headers: HEAD, body: new URLSearchParams(body)};
  const response = await fetch(path, options);
  if (!response.ok) throw new Error(serverText(await response.text()) || t('Error {0}', response.status));
  return response.json();
}

function post(path, body, done) {
  return call(path, body).then(r => { toast(done || t('Saved')); return r; })
    .catch(e => toast(e.message, true));
}

// ---- settings ----
// Built again on every language switch.
function buildSettings(data) {
  for (const section of new Set(FIELDS.map(f => f[0]))) $(section).textContent = '';
  for (const [section, key, label, kind, extra, step] of FIELDS) {
    const row = document.createElement('label');
    const text = document.createElement('span');
    text.textContent = t(label);
    row.appendChild(text);
    const range = data.range[key];
    let input;
    if (kind === 'select') {
      input = document.createElement('select');
      (extra || data.effects).forEach((name, i) => input.add(new Option(t(name), i)));
    } else if (kind === 'pin') {
      input = document.createElement('select');
      data[extra].forEach(pin => input.add(new Option('GPIO ' + pin, pin)));
    } else {
      input = document.createElement('input');
      input.type = kind === 'check' ? 'checkbox' : kind === 'range' ? 'range' : kind === 'time' ? 'time' : 'number';
      if (kind === 'degrees') { input.className = 'wide'; input.step = 0.0001; input.min = range[0] / 1e4; input.max = range[1] / 1e4; }
      else if (kind !== 'check' && kind !== 'time') { input.min = range[0]; input.max = range[1]; if (step) input.step = step; }
    }
    input.id = 'f_' + key;
    row.appendChild(input);
    if (kind === 'range' || (kind === 'number' && extra)) {
      const unit = document.createElement('small');
      unit.className = 'unit';
      unit.id = 'u_' + key;
      unit.textContent = t(extra);
      row.appendChild(unit);
    }
    input.onchange = () => {
      let value = kind === 'check' ? (input.checked ? 1 : 0) :
        kind === 'degrees' ? Math.round(input.value * 1e4) :
        kind === 'time' ? minutesOf(input.value) : Math.round(input.value);
      if (!Number.isFinite(value)) return;
      post('/api/settings', {[key]: value}).then(r => {
        fillSettings(r || lastSettings);  // refused: back to what the controller has
        if (r && r.restarting) toast(t('Saved. Restarting with the LED strip on GPIO {0}...', r.values.pinLed));
      });
    };
    if (kind === 'range') input.oninput = () => $('u_' + key).textContent = input.value + ' %';
    $(section).appendChild(row);
  }
  fillSettings(data);
}

function fillSettings(data) {
  lastSettings = data;
  values = data.values;
  for (const [, key, , kind] of FIELDS) {
    const input = $('f_' + key), value = data.values[key];
    if (document.activeElement === input && kind !== 'check' && kind !== 'select' && kind !== 'pin') continue;
    if (kind === 'check') input.checked = value !== 0;
    else if (kind === 'degrees') input.value = value / 1e4;
    else if (kind === 'time') input.value = hhmm(value);
    else input.value = value;
    if (kind === 'range') $('u_' + key).textContent = value + ' %';
  }
  $('tryUnder').hidden = !values.under;
  $('f_xmasStart').disabled = !!values.xmasSunset;  // the controller works the start out itself
  if (data.christmasLooks) $('xmasNote').textContent = t('Every day between these two times (local time) all steps are lit with ' +
    'the Christmas looks, one after another: {0}. Walking makes no difference then; outside these hours the stairs work ' +
    'as usual. The same two times mean all day. With "Start at sunset" they begin at the real sunset of each day, the ' +
    'one in the header (the night shifts below do not move it).', data.christmasLooks.map(name => t(name)).join(', '));
}

// ---- status ----
const clock = s => new Date(s * 1000).toLocaleTimeString(locale(), {hour: '2-digit', minute: '2-digit'});
const STARTS = {power: 'power-up', restart: 'a restart', crash: 'a crash', watchdog: 'a hang',
  brownout: 'a drop in the supply voltage'};
const ago = s => s < 0 ? t('has not fired yet') : s < 90 ? t('fired {0} s ago', s) : t('fired {0} min ago', Math.round(s / 60));

function stateText(s) {
  if (s.reason === 'christmas') return t('Christmas mode: {0}', t(s.look));
  if (s.reason === 'always_on') return t('Always on');
  if (s.reason === 'off') return t('Switched off');
  if (s.phase === 'active') {
    if (s.twoWay && s.events.length && s.events[0].type === 'christmas_ended') return t('Christmas hours are over: lights stay on until all is quiet');
    if (s.twoWay) return t('Both sensors fired close together: lights stay on until all is quiet');
    const way = s.direction > 0 ? 'from the first step to the last' : 'from the last step to the first';
    return s.occupants > 1 ? t('{0} people on the stairs, walking ' + way, s.occupants) : t('Someone on the stairs, walking ' + way);
  }
  if (s.phase === 'leaving') return t('The walker has arrived, going dark in a moment');
  if (s.phase === 'switching_off') return t('Going dark behind the walker');
  if (s.under.lit) return t('Somebody under the stairs: the top steps are lit');
  return t(s.glowing ? 'Fading out' : 'Dark, waiting for movement');
}

// The header: where the stairs are, and today's sunset and sunrise. The controller reports
// the last and the next of them (one is always a sunset, the other a sunrise) with the
// night shifts included, so the shifts are taken off again here.
const degrees = (e4, plus, minus) => (Math.abs(e4) / 1e4).toFixed(2) + '° ' + t(e4 < 0 ? minus : plus);
function showSunTimes(s) {
  if (values.latE4 !== undefined) $('place').textContent = degrees(values.latE4, 'N', 'S') + ', ' + degrees(values.lonE4, 'E', 'W');
  const events = s.sun ? [s.sun.previous, s.sun.next].filter(e => e) : [];
  const set = events.find(e => e.sunset), rise = events.find(e => !e.sunset);
  $('setBox').hidden = !set;
  $('riseBox').hidden = !rise;
  if (set) $('sunset').textContent = clock(set.t - (values.sunsetShift || 0) * 60);
  if (rise) $('sunrise').textContent = clock(rise.t - (values.sunriseShift || 0) * 60);
}

function nightText(s) {
  const next = s.sun && s.sun.next ? clock(s.sun.next.t) : null;
  const from = s.xmasFrom >= 0 ? s.xmasFrom : values.xmasStart;
  const hours = from === values.xmasEnd ? t('all day') :
    values.xmasSunset ? t('from sunset, {0}, to {1}', hhmm(from), hhmm(values.xmasEnd)) :
    t('from {0} to {1}', hhmm(from), hhmm(values.xmasEnd));
  const xmas = values.xmas && s.clockSet ? t(' Christmas mode {0}.', hours) : '';
  switch (s.reason) {
    case 'christmas': return t('Christmas hours, {0}: all steps lit, walking makes no difference.', hours);
    case 'night': return t('It is night: the stairs react to movement.') + (next ? t(' Sunrise at {0}.', next) : '') + xmas;
    case 'day': return t('It is day: the stairs rest.') + (next ? t(' They wake at sunset, {0}.', next) : '') + xmas;
    case 'waiting_for_clock': return t('Just started, waiting for the clock.');
    case 'no_clock': return t('The clock is not set (no internet yet), so every hour counts as night.') +
      (values.xmas ? t(' Christmas mode waits for the clock.') : '');
    case 'any_time': return t('The stairs react to movement day and night.') + xmas;
    case 'always_on': return xmas.trim();
    default: return '';
  }
}

function sensorLine(el, name, d) {
  el.textContent = '';
  const dot = document.createElement('span');
  dot.className = 'dot' + (d.stuck ? ' bad' : d.active ? ' on' : '');
  el.appendChild(dot);
  const state = t(d.stuck ? 'reports movement without a break (check the wiring and its time knob)' :
    d.active ? 'sees movement' : 'quiet');
  const length = d.pulse && !d.active ? t(', for {0} s', decimal(d.pulse / 1000)) : '';
  el.appendChild(document.createTextNode(t(name) + ': ' + state + ', ' + ago(d.ago) + length));
  el.className = d.stuck ? 'bad' : '';
}

function eventText(e) {
  const where = e.end ? 'last' : 'first';
  const fired = t('Sensor at the ' + where + ' step fired');
  switch (e.type) {
    case 'started': return fired + t(': lights on from there');
    case 'ignored': return e.n > 1 ? t('Movement ignored {0} times: the stairs were resting', e.n) : t('Movement ignored: the stairs were resting');
    case 'joined': return fired + t(' again: now expecting {0} arrivals at the other end', e.n);
    case 'both_ends': return fired + t(' too soon to be the same person: lights stay on until all is quiet');
    case 'arrived': return fired + (e.n ? t(': one arrived, {0} more expected', e.n) : t(': walker arrived, going dark shortly'));
    case 'arrived_again': return fired + t(' again: the wait starts over');
    case 'came_back': return fired + t(' during the wait: lights stay on');
    case 'noted': return fired + t(': nothing changes, waiting for quiet');
    case 'going_dark': return t('Going dark, starting at the ' + where + ' step');
    case 'timed_out': return t('No movement for a while: fading out');
    case 'under_lit': return t('Sensor under the stairs fired: the top steps light up');
    case 'under_dark': return t('Nobody under the stairs any more: the top steps go dark');
    case 'christmas_began': return t('Christmas hours began: all steps lit, the looks change in turn');
    case 'christmas_ended': return t('Christmas hours are over');
  }
  return e.type;
}

// Event times come as milliseconds on the controller's own clock. They are shown as time
// of day, to a tenth of a second, so the gaps between two sensors can be read off.
let clockOffset = null, lastUp = 0, eventsShown = '';
function showEvents(s) {
  if (clockOffset === null || s.upMs < lastUp) clockOffset = Date.now() - s.upMs;
  lastUp = s.upMs;
  const key = s.events.length + '/' + (s.events.length ? s.events[0].at + '/' + s.events[0].n : '');
  if (key === eventsShown) return;
  eventsShown = key;
  const two = n => String(n).padStart(2, '0');
  $('noEvents').hidden = s.events.length > 0;
  $('events').textContent = '';
  for (const e of s.events) {
    const at = new Date(clockOffset + e.at);
    const row = document.createElement('div');
    row.className = 'ev';
    const time = document.createElement('time');
    time.textContent = two(at.getHours()) + ':' + two(at.getMinutes()) + ':' + two(at.getSeconds()) + '.' + Math.floor(at.getMilliseconds() / 100);
    const text = document.createElement('span');
    text.textContent = eventText(e);
    row.append(time, text);
    $('events').appendChild(row);
  }
}

// What to do next, once new Wi-Fi details have been saved: the name of the network. It
// stays on the page, because after the restart the page is most likely out of the
// controller's reach, and it goes when the controller is heard from again after that restart.
let wifiNote = '';
const wifiNoteText = () => t('Saved. The controller restarts and joins "{0}". Join the same network with this phone, ' +
  'then open http://scalium.local. If the network "Scalium-Setup" shows up again within a minute, ' +
  'the name or the password was not right: join it and enter them again.', wifiNote);

let stairsBuilt = 0, hadStatus = false;
function showStatus(s) {
  lastStatus = s;
  if (stairsBuilt !== s.lit.length) {
    $('stairs').textContent = '';
    for (let i = 0; i < s.lit.length; i++) $('stairs').appendChild(document.createElement('i'));
    stairsBuilt = s.lit.length;
  }
  [...$('stairs').children].forEach((el, i) => el.className = s.lit[i] === '1' ? 'on' : '');
  $('state').textContent = stateText(s);
  $('night').textContent = nightText(s);
  sensorLine($('s0'), 'Sensor at the first step', s.sensors[0]);
  sensorLine($('s1'), 'Sensor at the last step', s.sensors[1]);
  $('s2').hidden = !s.under.on;
  if (s.under.on) sensorLine($('s2'), 'Sensor under the stairs', s.sensors[2]);
  let power = t('Drawing about {0} A of {1} A', decimal(s.mA / 1000), decimal(s.limitMa / 1000));
  if (s.limited) {
    const slider = $(s.christmas ? 'f_xmasBright' : 'f_brightness');
    const asked = slider ? +slider.value : 0;
    power += s.shown / 10 < asked - 0.5 ?
      t('. Brightness is held at {0} %: all that the power supply can give to every step at once.', Math.round(s.shown / 10)) :
      t(' (dimmed a little to stay within the power supply)');
  }
  $('power').textContent = power;
  const w = s.wifi;
  if (s.upMs < lastUp) wifiNote = '';
  $('wifiState').textContent = wifiNote ? wifiNoteText() :
    w.connected ? t('Connected to "{0}", signal {1} dBm, address {2}', w.name, w.rssi, w.ip) :
    !w.name ? t('Not set up yet.') :
    w.setup ? t('Has not managed to join "{0}". If the name or the password is not right, enter them again below.', w.name) :
    t('Trying to reach "{0}"...', w.name);
  $('wifiFirst').hidden = !!w.name;
  $('sub').textContent = s.clockSet ? new Date(s.time * 1000).toLocaleString(locale()) : t('Staircase lighting');
  showSunTimes(s);
  // With "Start at sunset" the time field shows today's sunset, as the controller has it.
  if (values.xmasSunset && s.xmasFrom >= 0) $('f_xmasStart').value = hhmm(s.xmasFrom);
  const up = s.uptime, h = Math.floor(up / 3600), m = Math.floor(up % 3600 / 60);
  $('sys').textContent = t('Version {0}, running for {1} min, {2} walks. Last started by {3}. Free memory {4} kB.',
    s.version, (h ? t('{0} h ', h) : '') + m, s.walks, t(STARTS[s.start] || 'something unknown'), Math.round(s.heap / 1024)) +
    (s.localMin >= 0 ? t(' Its clock says {0} local time.', hhmm(s.localMin)) : '');
  showEvents(s);
  $('sys').className = s.start in STARTS && s.start !== 'power' && s.start !== 'restart' ? 'dim bad' : 'dim';
  if (!hadStatus && !w.connected) scan();  // setting up: offer the list straight away
  hadStatus = true;
}

function refresh() {
  call('/api/status').then(showStatus).catch(() => $('state').textContent = t('No answer from the controller...'));
}

// ---- actions ----
function trigger(end) { post('/api/trigger', {end}, t('Triggered')); }

function scan() {
  const list = $('wifiList');
  list.textContent = '';
  list.add(new Option(t('Searching...'), ''));
  const poll = () => call('/api/networks').then(r => {
    if (r.scanning) return setTimeout(poll, 1500);
    list.textContent = '';
    list.add(new Option(t(r.networks.length ? 'Choose a network' : 'None found'), ''));
    for (const n of r.networks) list.add(new Option(n.name + ' (' + n.rssi + (lang === 'uk' ? ' дБм)' : ' dBm)'), n.name));
  }).catch(() => setTimeout(poll, 3000));
  poll();
}

function saveWifi() {
  const name = $('wifiName').value, password = $('wifiPass').value;
  if (!name) return toast(t('Enter the network name'), true);
  if (password.length > 0 && password.length < 8) return toast(t('A Wi-Fi password has at least 8 characters'), true);
  post('/api/wifi', {name, password}, t('Saved. Restarting and connecting...')).then(r => {
    if (!r) return;
    wifiNote = name;
    $('wifiState').textContent = wifiNoteText();
  });
}

function restart() { post('/api/restart', {}, t('Restarting...')); }

function update() {
  const file = $('fw').files[0];
  if (!file) return toast(t('Choose the firmware file first'), true);
  const data = new FormData();
  data.append('firmware', file);
  const request = new XMLHttpRequest();
  request.open('POST', '/update');
  request.setRequestHeader('X-Requested-With', 'scalium');
  request.upload.onprogress = e => toast(t('Uploading {0} %', Math.round(100 * e.loaded / e.total)));
  request.onload = () => request.status === 200 ? toast(t('Installed. Restarting...')) :
    toast(serverText(request.responseText) || t('Update failed'), true);
  request.onerror = () => toast(t('Upload failed'), true);
  request.send(data);
}

setLanguage(lang);
call('/api/settings').then(buildSettings).catch(e => toast(e.message, true));
refresh();
setInterval(refresh, 1000);
</script>
</body>
</html>
)HTML";
