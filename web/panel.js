"use strict";
const el = id => document.getElementById(id);
const demo = location.protocol === "file:" || new URLSearchParams(location.search).has("demo");
const offline = link => ({link, history:[], elapsed:null});
let data = demo ? {link:"DEMO", mode:"BrewingMode", coffee:93.1, steam:126.4,
    water:"OK", target:93, history:[28.4, 30.1, 27.8], elapsed:null} : offline("Starting");
let automatic = null, manual = null, manualResult = null;
let sleeping = false, inspecting = false, showTarget = false, fahrenheit = false;
let lastEvent = performance.now(), lastTick = -1;
// 270-degree scale leaves a gap for the touch hint.
const xy = (degrees, radius) => {
    const a = degrees * Math.PI / 180;
    return [Math.sin(a)*radius,-Math.cos(a)*radius];
};
for (let i=0;i<=60;i++) {
    const a = i*4.5-135, major = i%10 === 0;
    const mark = document.createElementNS("http://www.w3.org/2000/svg","path");
    mark.setAttribute("d", "M"+xy(a,128)+" L"+xy(a,major?113:i%5?123:118));
    mark.setAttribute("stroke-width",major?1.9:0.95);
    el("marks").append(mark);
    if (major) {
        const text = document.createElementNS(mark.namespaceURI,"text");
        const [x,y] = xy(a,100);
        text.setAttribute("x",x);
        text.setAttribute("y",y+4);
        text.textContent = i;
        el("marks").append(text);
    }
}
const arc = p => "M"+xy(-135,134)+" A134 134 0 "+(p>40?1:0)+" 1 "+xy(p*4.5-135,134);
const ring = document.createElementNS(el("dial").namespaceURI,"path");
ring.setAttribute("d",arc(60));
ring.setAttribute("fill","none");
el("marks").append(ring);
function receive(next) {
    const now = performance.now();
    lastEvent = now;
    const previous = data;
    data = next;
    automatic = data.elapsed == null ? null : now - data.elapsed * 1000;
    if (automatic !== null || data.cleaning || (data.mode === "StandBy" && previous.mode !== data.mode)) {
        manual = manualResult = null;
        el("history").hidden = true;
    }
    if (previous.mode !== data.mode || previous.link !== data.link || automatic !== null || data.cleaning) {
        inspecting = sleeping = false;
        el("history").hidden = true;
    }
    if (previous.elapsed !== null && automatic === null && data.history.length) manualResult = null;
    update();
}

if (!demo) {
    const source = new EventSource("/events");
    source.onmessage = e => receive(JSON.parse(e.data));
    source.onerror = () => receive(offline("Server offline"));
}

function value(id, text) {
    if (el(id).textContent !== text) el(id).textContent = text;
}
function temperature(c) {
    if (c == null) return "—";
    return (fahrenheit ? c*1.8+32 : c).toFixed(1) + (fahrenheit ? "°F" : "°C");
}
function update() {
    const now = performance.now();
    if (!demo && now-lastEvent > 4000 && data.link !== "Server offline") {
        receive(offline("Server offline"));
        return;
    }
    const time = new Date();
    const clock = time.toLocaleTimeString("en-GB", {hour:"2-digit",minute:"2-digit"});
    const start = automatic ?? manual;
    const active = start !== null;
    const autoClock = data.mode === "StandBy" || (!demo && data.link !== "Bluetooth");
    el("sleep").hidden = active || data.cleaning || inspecting || (!sleeping && !autoClock);
    if (!el("sleep").hidden) {
        value("time", clock);
        value("date",time.toLocaleDateString("en-US",{weekday:"long",month:"long",day:"numeric"}));
        const status = data.mode === "StandBy" ? "Standby" : data.link;
        value("sleepStatus",demo ? "Demo · Tap to wake" : status+" · Tap for timer");
        return;
    }
    value("clock",clock);
    value("source",data.link);
    el("source").classList.toggle("live",data.link === "Bluetooth");
    const seconds = active ? Math.max(0,(now-start)/1000) : manualResult ?? data.history[0] ?? 0;
    const [whole, tenths] = seconds.toFixed(1).split(".");
    const label = data.cleaning ? "Backflushing" : active ? (automatic !== null ? "Brewing" :
        demo ? "Demo shot" : "Manual timer") : manualResult !== null ? "Manual result" :
        data.history.length ? "Last shot" : "Shot timer";
    document.body.classList.toggle("running",active);
    value("heading",label);
    value("major",data.cleaning ? "—" : whole.padStart(2,"0"));
    value("minor",data.cleaning ? "" : "."+tenths);
    el("unit").hidden = data.cleaning;
    el("digits").style.fontSize = whole.length > 2 ? "15cqh" : "";
    value("hint",data.cleaning ? "Cleaning" : automatic !== null ? "Linea Micra" :
        manual !== null ? "Tap to stop" : demo ? "Tap to start" :
        data.link === "Bluetooth" && data.mode === "BrewingMode" ? "Auto" :
        "Tap to start");
    const point = data.cleaning ? 0 : Math.min(seconds,60);
    if (point !== lastTick) {
        lastTick = point;
        el("needle").setAttribute("transform","rotate("+(point*4.5-135)+")");
        el("track").setAttribute("d",point?arc(point):"");
    }
    value("coffee",temperature(data.coffee));
    value("secondary",showTarget ? "Brew set" : "Steam");
    value("steam",temperature(showTarget ? data.target : data.steam));
    value("water",data.water ?? "—");
    el("water").classList.toggle("warn",data.water === "Refill");
    value("count",String(data.history.length).padStart(2,"0"));
}
el("face").onclick = () => {
    if (automatic !== null || data.cleaning) return;
    if (manual === null) manual = performance.now();
    else {
        manualResult = (performance.now()-manual)/1000;
        manual = null;
        if (demo) {
            data.history = [manualResult,...data.history.slice(0,4)];
            manualResult = null;
        }
    }
    update();
};
el("clock").onclick = () => {
    if (manual !== null || automatic !== null || data.cleaning) return;
    sleeping = true; inspecting = false; update();
};
el("sleep").onclick = () => { sleeping = false; inspecting = true; update(); };
el("units").onclick = () => { fahrenheit = !fahrenheit; update(); };
el("info").onclick = () => { showTarget = !showTarget; update(); };
el("recent").onclick = () => {
    if (automatic !== null || data.cleaning || manual !== null) return;
    el("records").replaceChildren();
    if (!data.history.length) value("records","No completed shots yet");
    data.history.forEach((s,i) => {
        const row = document.createElement("span");
        row.className = "entry";
        const number = document.createElement("small");
        number.textContent = i ? "−"+i : "Latest";
        row.append(number,s.toFixed(1)+" s");
        el("records").append(row);
    });
    el("history").hidden = false;
};
el("history").onclick = () => { el("history").hidden = true; };
update();
setInterval(update,50);

// Website neutrals and action red, plus visual approximations of gallery finishes.
const finishes = ["#ffffff","#bad8e4","#d0223c","#f9de58","#c1c5c7","#212529"];
let finish = 0;
function paint() {
    const dark = finish===2 || finish===5;
    const style = el("finish").parentElement.style;
    style.setProperty("--finish",finishes[finish]);
    style.setProperty("--title",dark?"#fff":"#212529");
    style.setProperty("--indicator",dark?"#fff":"#d0223c");
}
try { finish = Number(localStorage.getItem("finish")) || 0; } catch {}
if (!finishes[finish]) finish=0;
paint();
el("finish").onclick = () => {
    finish = (finish+1)%finishes.length;
    paint();
    try { localStorage.setItem("finish",finish); } catch {}
};
