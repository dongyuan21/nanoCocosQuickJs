// Signal Garden. Watch the lit beds, then tap them in the same order.
const beds = [0x44776b, 0xbc7347, 0x737baf, 0xb95772];
let sequence = [0], cursor = 0, clock = 0, showing = true, flash = -1, feedback = 0;
function bed(i) { return [8 + (i % 2) * 60, 32 + (i >> 1) * 54, 52, 46]; }
const pads = beds.map((_,i) => new stage.Rect(...bed(i)));
globalThis.scene = {
    frame(dt) {
        clock += dt;
        if (showing && clock >= sequence.length * .65) {
            showing = false;
            clock = 0;
        }
        feedback = Math.max(0, feedback - dt);
        stage.rect(0, 0, stage.width, stage.height, 0x152b33);
        const active = showing && clock % .65 < .4 ? sequence[Math.floor(clock / .65)] :
            (feedback > 0 ? flash : -1);
        for (let i = 0; i < 4; i++) {
            const [x,y,w,h] = bed(i);
            stage.rect(x,y,w,h,i === active ? 0xffe9a8 : beds[i]);
            for (let dot = 0; dot <= i; dot++)
                stage.rect(x + 8 + dot*9, y + h-10, 4, 4, 0x203b41);
        }
        stage.rect(8,14,Math.min(112,sequence.length*8),4,0xffe9a8);
        stage.rect(8,146,showing ? 10 : 52,3,showing ? 0xf7c667 : 0x91d6ac);
    },
    pointer(x,y,down) {
        if (!down || showing) return;
        const hit = pads.findIndex(pad => pad.contains(x,y));
        if (hit < 0) return;
        flash = hit; feedback = .18;
        if (hit !== sequence[cursor]) { sequence = [0]; cursor = 0; }
        else if (++cursor < sequence.length) return;
        else { sequence.push(Math.floor(Math.random()*4)); cursor = 0; }
        showing = true; clock = 0;
    }
};
