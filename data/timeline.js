// Private to the worker. The OBS process validates the entire result.
const events = [];
let cursor = 0;
let captionKey = "";
let style = null;
function captionStyle(value) {
    if (!value || typeof value !== "object" || Array.isArray(value) || style)
        throw Error(japanese ? "字幕の書式を設定できません。captionStyleを1回だけ呼び、設定をオブジェクトで渡してください。" :
            "Call captionStyle only once and pass an object with the caption settings.");
    style = value;
}
function captions(key) { captionKey = key; }
function seconds(value) {
    if (!Number.isFinite(value) || value < 0) throw Error((japanese ?
        "時間の指定が無効です。0以上の秒数を指定してください。入力値　" :
        "Time must be a nonnegative number of seconds. Received ") + value);
    return value;
}
function wait(dt) { cursor += seconds(dt); }
function at(t, fn) {
    const saved = cursor;
    cursor = seconds(t);
    fn();
    end = Math.max(end, cursor);
    cursor = saved;
}
let end = 0;
function parallel(...branches) {
    const start = cursor;
    let last = cursor;
    for (const fn of branches) {
        cursor = start;
        fn();
        last = Math.max(last, cursor);
    }
    cursor = last;
}
function emit(op, target, dt = 0, x = 0, y = 0, ease = "linear", text = "") {
    events.push({op, target, t: cursor, dt: seconds(dt), x, y, ease, text});
}
function source(name) {
    const handle = {
        position: (x,y) => emit("move",name,0,x,y),
        moveTo: (x,y,dt,ease) => emit("move",name,dt,x,y,ease),
        scaleTo: (scale,dt=0,ease) => emit("scale",name,dt,scale,0,ease),
        rotateTo: (angle,dt=0,ease) => emit("rotate",name,dt,angle,0,ease),
        show: () => emit("show",name),
        hide: () => emit("hide",name),
        fadeIn: dt => emit("show",name,dt),
        fadeOut: dt => emit("hide",name,dt),
        set: text => emit("text",name,0,0,0,"linear",text),
        play: (loop=false) => emit("play",name,0,loop?1:0),
        stop: () => emit("stop",name),
        volume: gain => emit("volume",name,0,gain)
    };
    for (const [method, run] of Object.entries(handle)) {
        handle[method] = (...args) => { run(...args); return handle; };
    }
    return handle;
}
const image = source, audio = source;
function scene(name, dt=0) { emit("scene",name,dt); }
function say(file, text, {delay=0, trim=0}={}) {
    const dt = lengths[file];
    // Let the player report unavailable media separately from script errors.
    if (!(dt>0)) return emit("say", file);
    if (!text || seconds(delay)+seconds(trim)>=dt) throw Error((japanese ?
        "字幕の文字列または表示時間が無効です。字幕を入力し、delayとtrimの合計を音声より短くしてください。対象　" :
        "Enter a caption and keep delay plus trim shorter than the audio duration. Check ") + file);
    emit("say",file,dt,delay,trim,"linear",text);
    wait(dt);
}
