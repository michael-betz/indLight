// The web interface, served from flash. Self-contained: no external resources.
#pragma once
#include <pgmspace.h>

static const char WEB_PAGE[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Christmas Tree</title>
<style>
:root {
	--red: #e0403a; --green: #2fa35a; --gold: #f5c04a; --snow: #eef4ff;
	--card: rgba(255, 255, 255, 0.07); --line: rgba(255, 255, 255, 0.14);
}
* { box-sizing: border-box; }
body {
	margin: 0; min-height: 100vh; color: var(--snow);
	font: 16px/1.4 system-ui, -apple-system, "Segoe UI", Roboto, sans-serif;
	background: radial-gradient(ellipse at top, #1b2a4f 0%, #0b1226 55%, #05070f 100%) fixed;
	overflow-x: hidden;
}
#snow { position: fixed; inset: 0; pointer-events: none; z-index: 0; }
.flake {
	position: absolute; top: -10px; color: #fff; opacity: .8;
	animation: fall linear infinite;
}
@keyframes fall {
	to { transform: translate(var(--drift), 105vh) rotate(360deg); }
}
main { position: relative; z-index: 1; max-width: 760px; margin: 0 auto; padding: 20px 16px 40px; }
header { display: flex; align-items: center; gap: 18px; margin-bottom: 18px; }
header svg { flex: none; width: 92px; height: 112px; filter: drop-shadow(0 0 12px rgba(80, 200, 120, .35)); }
h1 {
	margin: 0; font-size: clamp(26px, 6vw, 38px); letter-spacing: .5px;
	font-family: Georgia, "Times New Roman", serif;
	background: linear-gradient(90deg, var(--gold), #fff3c4, var(--gold));
	-webkit-background-clip: text; background-clip: text; color: transparent;
}
.sub { opacity: .65; font-size: 14px; }
.bulb { animation: blink 2.4s ease-in-out infinite; }
@keyframes blink { 50% { opacity: .25; } }
.star { animation: shine 3s ease-in-out infinite; transform-origin: 50px 12px; }
@keyframes shine { 50% { transform: scale(1.18); filter: drop-shadow(0 0 6px #ffd76a); } }

.card {
	background: var(--card); border: 1px solid var(--line); border-radius: 18px;
	padding: 16px 18px; margin-bottom: 16px; backdrop-filter: blur(6px);
}
.row { display: flex; align-items: center; gap: 14px; }
.grow { flex: 1; min-width: 0; }
.label { font-size: 12px; text-transform: uppercase; letter-spacing: 1.5px; opacity: .6; }
#now { font-size: 24px; font-weight: 600; white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
.bar { height: 6px; border-radius: 3px; background: rgba(255, 255, 255, .1); margin-top: 10px; overflow: hidden; }
.bar div {
	height: 100%; width: 0; border-radius: 3px; transition: width 1s linear;
	background: repeating-linear-gradient(-45deg, var(--red) 0 8px, #fff 8px 16px);
}
#countdown { font-size: 13px; opacity: .7; margin-top: 6px; }

button {
	font: inherit; color: inherit; cursor: pointer; border: 1px solid var(--line);
	background: rgba(255, 255, 255, .06); border-radius: 14px; padding: 10px 16px;
	transition: background .2s, transform .1s, box-shadow .2s;
}
button:hover { background: rgba(255, 255, 255, .13); }
button:active { transform: scale(.96); }
#power {
	width: 64px; height: 64px; border-radius: 50%; font-size: 28px; padding: 0; flex: none;
}
#power.on { background: radial-gradient(circle, #3fd47a, #1d7a42); box-shadow: 0 0 22px rgba(63, 212, 122, .6); }
#power.off { background: radial-gradient(circle, #5a2a2a, #2a1414); }

#modes { display: grid; grid-template-columns: repeat(auto-fill, minmax(140px, 1fr)); gap: 10px; }
.mode { display: flex; flex-direction: column; align-items: center; gap: 4px; padding: 14px 8px; }
.mode .ico { font-size: 30px; }
.mode.active {
	border-color: var(--gold); background: rgba(245, 192, 74, .16);
	box-shadow: 0 0 16px rgba(245, 192, 74, .35);
}

.ctl { display: grid; grid-template-columns: 130px 1fr 54px; align-items: center; gap: 10px; margin: 10px 0; }
.ctl output { text-align: right; opacity: .8; font-variant-numeric: tabular-nums; }
input[type=range] { width: 100%; accent-color: var(--gold); }
select {
	font: inherit; color: inherit; background: #17213d; border: 1px solid var(--line);
	border-radius: 10px; padding: 6px 10px;
}
input[type=color] { width: 54px; height: 36px; border: none; background: none; padding: 0; cursor: pointer; }
.switch { position: relative; width: 52px; height: 30px; flex: none; }
.switch input { opacity: 0; width: 0; height: 0; }
.switch span {
	position: absolute; inset: 0; border-radius: 15px; background: rgba(255, 255, 255, .15);
	transition: background .2s; cursor: pointer;
}
.switch span::before {
	content: ""; position: absolute; width: 24px; height: 24px; left: 3px; top: 3px;
	border-radius: 50%; background: #fff; transition: transform .2s;
}
.switch input:checked + span { background: var(--green); }
.switch input:checked + span::before { transform: translateX(22px); }

footer { text-align: center; font-size: 13px; opacity: .5; margin-top: 24px; }
#err { display: none; color: #ff9a8a; }
footer a, #dnline a { color: var(--gold); }
</style>
</head>
<body>
<div id="snow"></div>
<main>
	<header>
		<svg viewBox="0 0 100 120" aria-hidden="true">
			<rect x="44" y="100" width="12" height="14" rx="2" fill="#7a4a24"/>
			<polygon points="50,14 20,52 34,52 12,80 30,80 6,104 94,104 70,80 88,80 66,52 80,52" fill="#1f7a44"/>
			<polygon points="50,14 20,52 34,52 12,80 30,80 6,104 50,104" fill="#24904f"/>
			<g class="lights">
				<circle class="bulb" cx="40" cy="44" r="3.2" fill="#ff5a4e" style="animation-delay:0s"/>
				<circle class="bulb" cx="58" cy="48" r="3.2" fill="#ffd84e" style="animation-delay:.6s"/>
				<circle class="bulb" cx="30" cy="70" r="3.2" fill="#5ab8ff" style="animation-delay:1.2s"/>
				<circle class="bulb" cx="50" cy="66" r="3.2" fill="#ff5a4e" style="animation-delay:1.8s"/>
				<circle class="bulb" cx="70" cy="72" r="3.2" fill="#fff" style="animation-delay:.3s"/>
				<circle class="bulb" cx="22" cy="96" r="3.2" fill="#ffd84e" style="animation-delay:.9s"/>
				<circle class="bulb" cx="42" cy="92" r="3.2" fill="#c77dff" style="animation-delay:1.5s"/>
				<circle class="bulb" cx="62" cy="96" r="3.2" fill="#5ab8ff" style="animation-delay:2.1s"/>
				<circle class="bulb" cx="80" cy="94" r="3.2" fill="#ff5a4e" style="animation-delay:.45s"/>
			</g>
			<polygon class="star" fill="#ffd24a"
				points="50,2 53.5,9.5 61.5,10 55.3,15 57.5,23 50,18.5 42.5,23 44.7,15 38.5,10 46.5,9.5"/>
		</svg>
		<div>
			<h1>Office Christmas Tree</h1>
			<div class="sub" id="sub">Connecting to the North Pole&hellip;</div>
			<div class="sub" id="err">Can't reach the tree. Retrying&hellip;</div>
		</div>
	</header>

	<div class="card row">
		<button id="power" class="on" title="Lights on / off">&#9211;</button>
		<div class="grow">
			<div class="label">Now playing</div>
			<div id="now">&hellip;</div>
			<div class="bar"><div id="progress"></div></div>
			<div id="countdown"></div>
		</div>
		<button id="next" title="Surprise me">&#127873; Next</button>
	</div>

	<div class="card">
		<div class="label" style="margin-bottom:10px">Animations</div>
		<div id="modes"></div>
	</div>

	<div class="card">
		<div class="label">Settings</div>
		<div class="ctl">
			<span>&#9728;&#65039; Brightness</span>
			<input type="range" id="brightness" min="5" max="255">
			<output id="brightness_o"></output>
		</div>
		<div class="sub" id="dnline" style="margin:-4px 0 10px"></div>
		<div class="ctl">
			<span>&#128168; Speed</span>
			<input type="range" id="speed" min="10" max="400" step="10">
			<output id="speed_o"></output>
		</div>
		<div class="ctl">
			<span>&#128256; Shuffle</span>
			<div class="row">
				<label class="switch"><input type="checkbox" id="shuffle"><span></span></label>
				<select id="interval">
					<option value="60">every minute</option>
					<option value="120">every 2 min</option>
					<option value="180">every 3 min</option>
					<option value="300">every 5 min</option>
					<option value="600">every 10 min</option>
					<option value="900">every 15 min</option>
					<option value="1800">every 30 min</option>
				</select>
			</div>
			<span></span>
		</div>
		<div class="ctl">
			<span>&#127912; Color</span>
			<div class="row"><input type="color" id="color"><span class="sub">for &ldquo;Solid Color&rdquo;</span></div>
			<span></span>
		</div>
	</div>

	<footer id="footer"></footer>
</main>

<script>
const ICONS = {
	"Twinkle": "✨", "Rainbow": "\u{1F308}", "Candy Cane": "\u{1F36C}", "Confetti": "\u{1F38A}",
	"Juggle": "\u{1F939}", "Aurora": "\u{1F30C}", "Frost": "❄️", "Snowfall": "\u{1F328}️",
	"Shooting Stars": "\u{1F320}", "Fireworks": "\u{1F386}", "Candles": "\u{1F56F}️",
	"Retro Bulbs": "\u{1F4A1}", "Golden Glitter": "⭐", "Solid Color": "\u{1F3A8}", "Test Pattern": "\u{1F52C}"
};
const $ = id => document.getElementById(id);
let S = null, lastSync = 0;

async function api(q) {
	try {
		const r = await fetch(q ? "/api/set?" + q : "/api/state", {cache: "no-store"});
		S = await r.json();
		lastSync = Date.now();
		$("err").style.display = "none";
		render();
	} catch (e) {
		$("err").style.display = "block";
	}
}

function fmt(s) {
	s = Math.max(0, Math.round(s));
	return Math.floor(s / 60) + ":" + String(s % 60).padStart(2, "0");
}

function uptime(s) {
	const d = Math.floor(s / 86400), h = Math.floor(s / 3600) % 24, m = Math.floor(s / 60) % 60;
	return (d ? d + "d " : "") + (h ? h + "h " : "") + m + "m";
}

function setIfIdle(el, v) {
	if (document.activeElement !== el) el.value = v;
}

// "Night mode · brightness set by hand ... · Day & night settings"
function renderDayNightLine() {
	let h;
	if (!S.daynight) {
		h = "Day &amp; night mode is off";
	} else {
		h = S.night ? "\u{1F319} Night mode" : "\u2600\uFE0F Day mode";
		if (S.override)
			h += " &middot; brightness set by hand until the " + (S.night ? "morning" : "evening") +
				' (<a href="#" id="bauto">back to ' + (S.night ? "night" : "day") + " brightness</a>)";
	}
	$("dnline").innerHTML = h + ' &middot; <a href="/daynight">Day &amp; night settings</a>';
	const b = $("bauto");
	if (b) b.onclick = e => { e.preventDefault(); api("brightness=auto"); };
}

function render() {
	if (!S) return;
	const grid = $("modes");
	if (grid.children.length !== S.modes.length) {
		grid.innerHTML = "";
		S.modes.forEach((name, i) => {
			const b = document.createElement("button");
			b.className = "mode";
			b.innerHTML = '<span class="ico">' + (ICONS[name] || "\u{1F384}") + "</span>" + name;
			b.onclick = () => api("mode=" + i);
			grid.appendChild(b);
		});
	}
	[...grid.children].forEach((b, i) => b.classList.toggle("active", i === S.mode));

	$("now").textContent = (ICONS[S.modes[S.mode]] || "") + " " + (S.modes[S.mode] || "");
	$("power").className = S.power ? "on" : "off";

	setIfIdle($("brightness"), S.brightness);
	$("brightness_o").textContent = Math.round(S.brightness / 2.55) + "%";
	setIfIdle($("speed"), S.speed);
	$("speed_o").textContent = (S.speed / 100).toFixed(1) + "×";
	$("shuffle").checked = !!S.shuffle;
	setIfIdle($("interval"), S.interval);
	setIfIdle($("color"), "#" + S.color);
	renderDayNightLine();

	$("sub").textContent = S.n_leds + " lights · " + S.ip;
	$("footer").innerHTML = "Merry Christmas! \u{1F385} &middot; up " + uptime(S.uptime) +
		" &middot; " + S.fps + " fps &middot; WiFi " + S.rssi + " dBm" +
		" &middot; power cap: " + S.max_lit + " LEDs at full white" +
		' &middot; <a href="/daynight">Day &amp; night</a> &middot; <a href="/wifi">Wi-Fi settings</a> &middot; <a href="/led">LED setup</a>';
	tick();
}

// countdown between polls
function tick() {
	if (!S) return;
	const el = S.elapsed + (Date.now() - lastSync) / 1000;
	if (S.modes[S.mode] === "Test Pattern") {
		$("progress").style.width = "0";
		$("countdown").textContent = "Test pattern \u2014 shuffle paused. Scope trigger on GPIO2 (P4).";
	} else if (S.shuffle) {
		$("progress").style.width = Math.min(100, el / S.interval * 100) + "%";
		$("countdown").textContent = "Next animation in " + fmt(S.interval - el);
	} else {
		$("progress").style.width = "0";
		$("countdown").textContent = "Shuffle is off — staying on this one";
	}
}

$("power").onclick = () => api("power=" + (S && S.power ? 0 : 1));
$("next").onclick = () => api("next=1");
$("brightness").oninput = e => $("brightness_o").textContent = Math.round(e.target.value / 2.55) + "%";
$("brightness").onchange = e => api("brightness=" + e.target.value);
$("speed").oninput = e => $("speed_o").textContent = (e.target.value / 100).toFixed(1) + "×";
$("speed").onchange = e => api("speed=" + e.target.value);
$("shuffle").onchange = e => api("shuffle=" + (e.target.checked ? 1 : 0));
$("interval").onchange = e => api("interval=" + e.target.value + "&shuffle=1");
$("color").onchange = e => api("color=" + e.target.value.slice(1));

// let it snow
(function () {
	const snow = $("snow"), flakes = ["❄", "❅", "❆", "•"];
	for (let i = 0; i < 45; i++) {
		const f = document.createElement("span");
		f.className = "flake";
		f.textContent = flakes[i % flakes.length];
		f.style.left = Math.random() * 100 + "vw";
		f.style.fontSize = 8 + Math.random() * 16 + "px";
		f.style.opacity = .3 + Math.random() * .6;
		f.style.animationDuration = 8 + Math.random() * 14 + "s";
		f.style.animationDelay = -Math.random() * 20 + "s";
		f.style.setProperty("--drift", (Math.random() * 80 - 40) + "px");
		snow.appendChild(f);
	}
})();

api();
setInterval(api, 3000);
setInterval(tick, 1000);
</script>
</body>
</html>
)rawliteral";

// WiFi settings, also the captive portal of the setup network
static const char WIFI_PAGE[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Christmas Tree Wi-Fi</title>
<style>
:root { --gold: #f5c04a; --green: #2fa35a; --snow: #eef4ff; --line: rgba(255, 255, 255, 0.14); }
* { box-sizing: border-box; }
body {
	margin: 0; min-height: 100vh; color: var(--snow);
	font: 16px/1.4 system-ui, -apple-system, "Segoe UI", Roboto, sans-serif;
	background: radial-gradient(ellipse at top, #1b2a4f 0%, #0b1226 55%, #05070f 100%) fixed;
}
main { max-width: 520px; margin: 0 auto; padding: 24px 16px 40px; }
h1 {
	margin: 0 0 16px; font-family: Georgia, serif; font-size: 30px;
	background: linear-gradient(90deg, var(--gold), #fff3c4, var(--gold));
	-webkit-background-clip: text; background-clip: text; color: transparent;
}
.card {
	background: rgba(255, 255, 255, 0.07); border: 1px solid var(--line);
	border-radius: 18px; padding: 16px 18px; margin-bottom: 16px;
}
.label { font-size: 12px; text-transform: uppercase; letter-spacing: 1.5px; opacity: .6; margin-bottom: 8px; }
#status.ok { border-color: var(--green); }
#status.bad { border-color: #e0403a; }
#nets button {
	display: flex; justify-content: space-between; width: 100%; margin: 6px 0; text-align: left;
}
button, input {
	font: inherit; color: inherit; border: 1px solid var(--line); border-radius: 12px;
	background: rgba(255, 255, 255, .06); padding: 10px 14px;
}
button { cursor: pointer; }
button:hover { background: rgba(255, 255, 255, .13); }
input { width: 100%; margin-bottom: 10px; background: #17213d; }
#save { width: 100%; background: var(--green); border: none; font-weight: 600; }
.row { display: flex; gap: 8px; align-items: center; }
.sub { opacity: .65; font-size: 14px; }
a { color: var(--gold); }
</style>
</head>
<body>
<main>
	<h1>&#127876; Tree Wi-Fi</h1>
	<div class="card" id="status">Checking&hellip;</div>

	<div class="card">
		<div class="row" style="justify-content:space-between">
			<div class="label">Networks in range</div>
			<button id="rescan" style="padding:4px 10px">&#128260;</button>
		</div>
		<div id="nets" class="sub">Scanning&hellip;</div>
	</div>

	<div class="card">
		<div class="label">Connect to</div>
		<input id="ssid" placeholder="Network name" autocomplete="off" autocapitalize="off">
		<div class="row">
			<input id="pw" type="password" placeholder="Password" autocomplete="off">
			<button id="show" style="margin-bottom:10px" title="Show password">&#128065;</button>
		</div>
		<button id="save">Save &amp; connect</button>
		<p class="sub">The new network is only saved once the tree could connect to it.
		Otherwise it goes back to the old one.</p>
	</div>

	<p class="sub"><a href="/">&larr; Back to the tree</a></p>
</main>
<script>
const $ = id => document.getElementById(id);
let saving = false;

function esc(s) {
	return s.replace(/[&<>"]/g, c => ({"&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;"}[c]));
}

function bars(rssi) {
	return rssi > -55 ? "▂▄▆█" : rssi > -67 ? "▂▄▆" : rssi > -78 ? "▂▄" : "▂";
}

async function status() {
	try {
		const w = await (await fetch("/api/wifi", {cache: "no-store"})).json();
		const st = $("status");
		let h;
		if (w.state === "online") {
			h = "&#9989; Connected to <b>" + esc(w.ssid) + "</b><br><span class='sub'>" +
				"http://" + w.hostname + ".local &middot; http://" + w.ip + "</span>";
			if (saving)
				h += "<p>All set! Switch your device back to <b>" + esc(w.ssid) +
					"</b> and open <a href='http://" + w.hostname + ".local'>http://" + w.hostname + ".local</a></p>";
			st.className = "card ok";
		} else if (w.state === "trying") {
			h = "&#9203; Connecting to <b>" + esc(w.ssid) + "</b>&hellip;";
			st.className = "card";
		} else {
			h = "&#9888;&#65039; Not connected." + (w.error ? "<br><span class='sub'>" + esc(w.error) + "</span>" : "");
			st.className = "card bad";
		}
		if (w.ap)
			h += "<p class='sub'>Setup network <b>" + esc(w.ap_name) + "</b> is open.</p>";
		st.innerHTML = h;
	} catch (e) {
		$("status").innerHTML = saving
			? "&#9203; The tree is switching networks. If this page was opened over the old network, " +
			  "reconnect to the new one and open <b>http://tree.local</b>."
			: "Can't reach the tree.";
	}
}

async function scan() {
	$("nets").textContent = "Scanning…";
	for (let i = 0; i < 20; i++) {
		try {
			const r = await (await fetch("/api/wifi/scan", {cache: "no-store"})).json();
			if (!r.scanning) {
				const nets = $("nets");
				nets.innerHTML = r.networks.length ? "" : "No networks found.";
				for (const n of r.networks) {
					const b = document.createElement("button");
					b.innerHTML = "<span>" + (n.secure ? "&#128274; " : "") + esc(n.ssid) + "</span><span>" + bars(n.rssi) + "</span>";
					b.onclick = () => { $("ssid").value = n.ssid; $("pw").focus(); };
					nets.appendChild(b);
				}
				return;
			}
		} catch (e) {}
		await new Promise(r => setTimeout(r, 1500));
	}
	$("nets").textContent = "Scan failed, try again.";
}

$("save").onclick = async () => {
	const body = new URLSearchParams({ssid: $("ssid").value, password: $("pw").value});
	try {
		const r = await fetch("/api/wifi/save", {method: "POST", body});
		const j = await r.json();
		if (!r.ok) { alert(j.error); return; }
		saving = true;
		status();
	} catch (e) {
		alert("Can't reach the tree.");
	}
};
$("show").onclick = () => $("pw").type = $("pw").type === "password" ? "text" : "password";
$("rescan").onclick = scan;

status();
scan();
setInterval(status, 2000);
</script>
</body>
</html>
)rawliteral";

// LED strip setup: timing, color order, number of LEDs
static const char LED_PAGE[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Christmas Tree LED Setup</title>
<style>
:root { --gold: #f5c04a; --green: #2fa35a; --red: #e0403a; --snow: #eef4ff; --line: rgba(255, 255, 255, 0.14); }
* { box-sizing: border-box; }
body {
	margin: 0; min-height: 100vh; color: var(--snow);
	font: 16px/1.4 system-ui, -apple-system, "Segoe UI", Roboto, sans-serif;
	background: radial-gradient(ellipse at top, #1b2a4f 0%, #0b1226 55%, #05070f 100%) fixed;
}
main { max-width: 600px; margin: 0 auto; padding: 24px 16px 40px; }
h1 {
	margin: 0 0 16px; font-family: Georgia, serif; font-size: 30px;
	background: linear-gradient(90deg, var(--gold), #fff3c4, var(--gold));
	-webkit-background-clip: text; background-clip: text; color: transparent;
}
.card {
	background: rgba(255, 255, 255, 0.07); border: 1px solid var(--line);
	border-radius: 18px; padding: 16px 18px; margin-bottom: 16px;
}
.label { font-size: 12px; text-transform: uppercase; letter-spacing: 1.5px; opacity: .6; margin-bottom: 8px; }
.ctl { display: grid; grid-template-columns: 150px 1fr; align-items: center; gap: 10px; margin: 8px 0; }
button, input, select {
	font: inherit; color: inherit; border: 1px solid var(--line); border-radius: 12px;
	background: rgba(255, 255, 255, .06); padding: 8px 12px;
}
input, select { background: #17213d; width: 100%; }
button { cursor: pointer; }
button:hover { background: rgba(255, 255, 255, .13); }
.row { display: flex; gap: 8px; flex-wrap: wrap; }
.sub { opacity: .7; font-size: 14px; }
#wave { width: 100%; height: 90px; display: block; margin: 6px 0; }
#result { font-variant-numeric: tabular-nums; }
#msg { min-height: 1.4em; }
#msg.err { color: #ff9a8a; }
#msg.ok { color: #8fe3a9; }
#save { background: var(--green); border: none; font-weight: 600; }
a { color: var(--gold); }
</style>
</head>
<body>
<main>
	<h1>&#128161; LED Setup</h1>

	<div class="card">
		<div class="label">Timing</div>
		<svg id="wave" viewBox="0 0 600 90" preserveAspectRatio="none"></svg>
		<div id="result" class="sub"></div>
		<div class="ctl"><span>Slot length</span><select id="div"></select></div>
		<div class="ctl"><span>Slots per bit</span><input id="slots" type="number" min="2" max="16"></div>
		<div class="ctl"><span>&ldquo;0&rdquo; high slots</span><input id="t0h" type="number" min="1" max="15"></div>
		<div class="ctl"><span>&ldquo;1&rdquo; high slots</span><input id="t1h" type="number" min="2" max="15"></div>
		<div class="label" style="margin-top:14px">Presets</div>
		<div class="row" id="presets"></div>
	</div>

	<div class="card">
		<div class="label">Strip</div>
		<div class="ctl"><span>Color order</span><select id="order"></select></div>
		<div class="ctl"><span>Number of LEDs</span><input id="n_leds" type="number" min="1"></div>
	</div>

	<div class="card">
		<div class="label">Check it</div>
		<div class="row">
			<button id="test">&#128300; Test pattern</button>
			<button id="anim">&#127876; Back to animations</button>
		</div>
		<p class="sub">The test pattern shows LED&nbsp;1 <b>green</b>, LED&nbsp;2 <b>blue</b>, LED&nbsp;3 <b>white</b>,
		LED&nbsp;4 <b>red</b>, then repeating (LED&nbsp;0 is nearly white).
		Wrong colors: change the color order. White or random LEDs: change the timing.</p>
	</div>

	<div class="card">
		<div class="row">
			<button id="save">Save</button>
			<button id="defaults">Defaults</button>
		</div>
		<p id="msg" class="sub"></p>
		<p class="sub">Changes apply right away. Without saving they are gone after a restart,
		so a bad setting can always be undone by power cycling.</p>
	</div>

	<p class="sub"><a href="/">&larr; Back to the tree</a></p>
</main>
<script>
const $ = id => document.getElementById(id);
const PRESETS = [
	["WS2812B", 32, 6, 2, 4],
	["Short \u201C0\u201D (200 ns)", 32, 6, 1, 4],
	["SK6812", 24, 8, 2, 4],
	["WS2811 slow mode (400 kHz)", 40, 10, 2, 5],
];
let L = null, timer = null;

function validDiv(d) {
	for (let a = 2; a <= 63; a++)
		if (d % a === 0 && d / a >= 2 && d / a <= 63) return true;
	return false;
}

function msg(text, cls) {
	$("msg").textContent = text;
	$("msg").className = "sub " + (cls || "");
}

function draw() {
	const div = +$("div").value, slots = +$("slots").value, t0 = +$("t0h").value, t1 = +$("t1h").value;
	const ns = div * 6.25, bit = slots * ns;
	$("result").innerHTML =
		"“0”: " + t0 * ns + " ns high, " + (slots - t0) * ns + " ns low &middot; " +
		"“1”: " + t1 * ns + " ns high, " + (slots - t1) * ns + " ns low<br>" +
		"bit: " + bit + " ns (" + Math.round(1e6 / bit) + " kHz)";
	// waveform of a "0" followed by a "1"
	const w = 600 / (2 * slots), hi = 15, lo = 70;
	let pts = [], x = 0;
	for (const h of [t0, t1]) {
		pts.push(x + "," + lo, x + "," + hi, (x + h * w) + "," + hi, (x + h * w) + "," + lo);
		x += slots * w;
	}
	pts.push("600," + lo);
	let svg = '<line x1="300" y1="5" x2="300" y2="85" stroke="rgba(255,255,255,.25)" stroke-dasharray="4 4"/>';
	for (let i = 1; i < 2 * slots; i++)
		svg += '<line x1="' + i * w + '" y1="72" x2="' + i * w + '" y2="78" stroke="rgba(255,255,255,.3)"/>';
	svg += '<polyline fill="none" stroke="#f5c04a" stroke-width="3" points="' + pts.join(" ") + '"/>';
	svg += '<text x="6" y="88" fill="#aab" font-size="11">0</text><text x="306" y="88" fill="#aab" font-size="11">1</text>';
	$("wave").innerHTML = svg;
}

function render() {
	$("div").value = L.div;
	$("slots").value = L.slots;
	$("t0h").value = L.t0h;
	$("t1h").value = L.t1h;
	$("order").value = L.order;
	$("n_leds").value = L.n_leds;
	$("n_leds").max = L.max_leds;
	draw();
}

async function call(path) {
	try {
		const r = await fetch(path, {cache: "no-store"});
		const j = await r.json();
		if (!r.ok) { msg(j.error, "err"); return false; }
		L = j;
		render();
		return true;
	} catch (e) {
		msg("Can't reach the tree.", "err");
		return false;
	}
}

function apply() {
	draw();
	clearTimeout(timer);
	timer = setTimeout(async () => {
		const q = new URLSearchParams({
			div: $("div").value, slots: $("slots").value, t0h: $("t0h").value, t1h: $("t1h").value,
			order: $("order").value, n_leds: $("n_leds").value,
		});
		if (await call("/api/led/set?" + q)) msg("Applied, not saved yet.");
	}, 300);
}

async function init() {
	for (let d = 8; d <= 128; d++) {
		if (!validDiv(d)) continue;
		const o = document.createElement("option");
		o.value = d;
		o.textContent = (d * 6.25) + " ns (" + (160 / d).toFixed(2) + " MHz)";
		$("div").appendChild(o);
	}
	for (const p of PRESETS) {
		const b = document.createElement("button");
		b.textContent = p[0];
		b.onclick = () => {
			[$("div").value, $("slots").value, $("t0h").value, $("t1h").value] = p.slice(1);
			apply();
		};
		$("presets").appendChild(b);
	}
	await call("/api/led");
	for (const o of L.orders) {
		const e = document.createElement("option");
		e.value = e.textContent = o;
		$("order").appendChild(e);
	}
	render();
	for (const id of ["div", "slots", "t0h", "t1h", "order", "n_leds"])
		$(id).addEventListener("input", apply);
}

$("save").onclick = async () => { if (await call("/api/led/save")) msg("Saved.", "ok"); };
$("defaults").onclick = async () => { if (await call("/api/led/defaults")) msg("Defaults applied, not saved yet."); };
$("test").onclick = () => fetch("/api/set?mode=test", {cache: "no-store"});
$("anim").onclick = () => fetch("/api/set?shuffle=1&next=1", {cache: "no-store"});
init();
</script>
</body>
</html>
)rawliteral";

// Day & night mode settings
static const char DAYNIGHT_PAGE[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Christmas Tree Day &amp; Night</title>
<style>
:root { --gold: #f5c04a; --green: #2fa35a; --snow: #eef4ff; --line: rgba(255, 255, 255, 0.14); }
* { box-sizing: border-box; }
body {
	margin: 0; min-height: 100vh; color: var(--snow);
	font: 16px/1.4 system-ui, -apple-system, "Segoe UI", Roboto, sans-serif;
	background: radial-gradient(ellipse at top, #1b2a4f 0%, #0b1226 55%, #05070f 100%) fixed;
}
main { max-width: 600px; margin: 0 auto; padding: 24px 16px 40px; }
h1 {
	margin: 0 0 16px; font-family: Georgia, serif; font-size: 30px;
	background: linear-gradient(90deg, var(--gold), #fff3c4, var(--gold));
	-webkit-background-clip: text; background-clip: text; color: transparent;
}
.card {
	background: rgba(255, 255, 255, 0.07); border: 1px solid var(--line);
	border-radius: 18px; padding: 16px 18px; margin-bottom: 16px;
}
.label { font-size: 12px; text-transform: uppercase; letter-spacing: 1.5px; opacity: .6; margin-bottom: 8px; }
.ctl { display: grid; grid-template-columns: 130px 1fr 54px; align-items: center; gap: 10px; margin: 10px 0; }
.ctl output { text-align: right; opacity: .8; font-variant-numeric: tabular-nums; }
.row { display: flex; gap: 8px; align-items: center; flex-wrap: wrap; }
.sub { opacity: .7; font-size: 14px; }
input[type=range] { width: 100%; accent-color: var(--gold); }
button, select, input[type=time] {
	font: inherit; color: inherit; border: 1px solid var(--line); border-radius: 10px;
	background: #17213d; padding: 6px 10px; color-scheme: dark;
}
button { cursor: pointer; background: rgba(255, 255, 255, .06); }
#days button { padding: 4px 8px; font-size: 14px; }
#days button.on {
	border-color: var(--gold); background: rgba(245, 192, 74, .18); box-shadow: 0 0 10px rgba(245, 192, 74, .3);
}
#state { font-size: 20px; margin: 4px 0; }
.switch { position: relative; width: 52px; height: 30px; flex: none; }
.switch input { opacity: 0; width: 0; height: 0; }
.switch span {
	position: absolute; inset: 0; border-radius: 15px; background: rgba(255, 255, 255, .15);
	transition: background .2s; cursor: pointer;
}
.switch span::before {
	content: ""; position: absolute; width: 24px; height: 24px; left: 3px; top: 3px;
	border-radius: 50%; background: #fff; transition: transform .2s;
}
.switch input:checked + span { background: var(--green); }
.switch input:checked + span::before { transform: translateX(22px); }
.off { opacity: .45; pointer-events: none; }
.wide { grid-column: span 2; }
a { color: var(--gold); }
#err { display: none; color: #ff9a8a; }
</style>
</head>
<body>
<main>
	<h1>&#127769; Day &amp; Night</h1>
	<p class="sub" id="err">Can't reach the tree. Retrying&hellip;</p>

	<div class="card">
		<div class="row" style="justify-content:space-between">
			<label class="row" style="cursor:pointer">
				<span class="switch"><input type="checkbox" id="enabled"><span></span></span>
				<b>Day &amp; Night mode</b>
			</label>
			<span class="sub" id="clock"></span>
		</div>
		<div id="state"></div>
		<p class="sub">During office hours the tree runs normally. Outside of them it gets dim,
		slower, and only shows the calm animations. When off, it's always day.</p>
	</div>

	<div class="card">
		<div class="label">Brightness</div>
		<div class="ctl">
			<span>&#9728;&#65039; Day</span>
			<input type="range" id="dbright" min="5" max="255">
			<output id="dbright_o"></output>
		</div>
		<div id="nightctl">
			<div class="ctl">
				<span>&#127769; Night</span>
				<input type="range" id="nbright" min="1" max="255">
				<output id="nbright_o"></output>
			</div>
			<div class="ctl">
				<span>&#128034; Night speed</span>
				<input type="range" id="nspeed" min="10" max="100" step="5">
				<output id="nspeed_o"></output>
			</div>
		</div>
	</div>

	<div class="card" id="sched">
		<div class="label">Office hours</div>
		<div class="ctl">
			<span>&#128188; Hours</span>
			<div class="row wide"><input type="time" id="day_start"> &ndash; <input type="time" id="day_end"></div>
		</div>
		<div class="ctl">
			<span>&#128197; Days</span>
			<div class="row wide" id="days" style="gap:4px"></div>
		</div>
		<div class="ctl">
			<span>&#127760; Time zone</span>
			<select id="tz" class="wide"></select>
		</div>
	</div>

	<p class="sub">Changes are saved automatically. The brightness slider on the home page
	overrides these until the next switch between day and night.</p>
	<p class="sub"><a href="/">&larr; Back to the tree</a></p>
</main>
<script>
const $ = id => document.getElementById(id);
const DAYS = ["Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"];
const toMin = t => +t.slice(0, 2) * 60 + +t.slice(3);
const pct = v => Math.round(v / 2.55) + "%";
let S = null;

async function api(q) {
	try {
		const r = await fetch(q ? "/api/set?" + q : "/api/state", {cache: "no-store"});
		S = await r.json();
		$("err").style.display = "none";
		render();
	} catch (e) {
		$("err").style.display = "block";
	}
}

function setIfIdle(el, v) {
	if (document.activeElement !== el) el.value = v;
}

// "Night mode · until Mon 08:00"
function stateText() {
	const icon = S.night ? "\u{1F319} Night mode" : "☀️ Day mode";
	if (!S.daynight)
		return "☀️ Always day";
	if (!S.time)
		return icon + ' <span class="sub">&middot; waiting for the time from the internet</span>';
	const st = toMin(S.day_start), en = toMin(S.day_end);
	const isDay = (wd, m) => !!(S.days >> wd & 1) && (st <= en ? m >= st && m < en : m >= st || m < en);
	let wd = S.wday, m = toMin(S.time);
	const cur = isDay(wd, m);
	for (let i = 1; i <= 8 * 1440; i++) {
		if (++m >= 1440) { m = 0; wd = (wd + 1) % 7; }
		if (isDay(wd, m) !== cur) {
			const hm = String(Math.floor(m / 60)).padStart(2, "0") + ":" + String(m % 60).padStart(2, "0");
			return icon + ' <span class="sub">&middot; until ' + (wd === S.wday && i < 1440 ? "" : DAYS[wd] + " ") + hm + "</span>";
		}
	}
	return icon;
}

function render() {
	$("enabled").checked = !!S.daynight;
	$("sched").className = "card" + (S.daynight ? "" : " off");
	$("nightctl").className = S.daynight ? "" : "off";
	$("clock").textContent = S.time ? "\u{1F552} " + S.time : "";
	$("state").innerHTML = stateText();
	setIfIdle($("day_start"), S.day_start);
	setIfIdle($("day_end"), S.day_end);
	const days = $("days");
	if (!days.children.length) {
		DAYS.forEach((d, i) => {
			const b = document.createElement("button");
			b.textContent = d.slice(0, 2);
			b.onclick = () => {
				const mask = S.days ^ (1 << i);
				let q = "";
				for (let k = 0; k < 7; k++) if (mask >> k & 1) q += k + 1;
				api("days=" + (q || "none"));
			};
			days.appendChild(b);
		});
	}
	[...days.children].forEach((b, i) => b.classList.toggle("on", !!(S.days >> i & 1)));
	const tz = $("tz");
	if (!tz.children.length) {
		S.tzs.forEach((name, i) => {
			const o = document.createElement("option");
			o.value = i;
			o.textContent = name;
			tz.appendChild(o);
		});
	}
	setIfIdle(tz, S.tz);
	setIfIdle($("dbright"), S.day_brightness);
	$("dbright_o").textContent = pct(S.day_brightness);
	setIfIdle($("nbright"), S.night_brightness);
	$("nbright_o").textContent = pct(S.night_brightness);
	setIfIdle($("nspeed"), S.night_speed);
	$("nspeed_o").textContent = S.night_speed + "%";
}

$("enabled").onchange = e => api("daynight=" + (e.target.checked ? "on" : "off"));
$("day_start").onchange = e => e.target.value && api("daystart=" + e.target.value);
$("day_end").onchange = e => e.target.value && api("dayend=" + e.target.value);
$("tz").onchange = e => api("tz=" + e.target.value);
$("dbright").oninput = e => $("dbright_o").textContent = pct(e.target.value);
$("dbright").onchange = e => api("daybrightness=" + e.target.value);
$("nbright").oninput = e => $("nbright_o").textContent = pct(e.target.value);
$("nbright").onchange = e => api("nightbrightness=" + e.target.value);
$("nspeed").oninput = e => $("nspeed_o").textContent = e.target.value + "%";
$("nspeed").onchange = e => api("nightspeed=" + e.target.value);

api();
setInterval(api, 3000);
</script>
</body>
</html>
)rawliteral";
