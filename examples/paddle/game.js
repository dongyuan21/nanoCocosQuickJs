// Ferry Light. Steer the landing bar to return the moving beacon.
let bar = 80, x = 80, y = 27, vx = 36, vy = 48, streak = 0;
function reset() { x = 80; y = 27; vx = 36; vy = 48; streak = 0; }
const field = stage.root.child().setRect(160,120,0x142939);
const stars = field.child().setPosition(10,16);
for (let row = 0; row < 4; row++)
    for (let col = 0; col < 7; col++)
        stars.child().setPosition(col*22,row*22).setRect(1,1,0x476973);
field.child().setPosition(0,4).setRect(160,1,0x50898a);
const landing = field.child().setPosition(64,103).setRect(32,4,0x63debf);
const beacon = stage.prefabs.beacon(field);
const progress = field.child().setPosition(4,114);
globalThis.scene = {
    frame(dt) {
        const previousY = y;
        x += vx * dt; y += vy * dt;
        if (x <= 3 || x >= 157) { x = Math.max(3,Math.min(157,x)); vx = -vx; }
        if (y <= 8) { y = 8; vy = Math.abs(vy); }
        if (vy > 0 && previousY < 100 && y >= 100 && Math.abs(bar-x) <= 19) {
            y = 100; vy = -Math.min(88,Math.abs(vy)+3); streak++;
            vx = Math.max(-72,Math.min(72,vx + (x-bar)*1.5));
        }
        if (y > 123) reset();
        landing.setPosition(bar-16,103);
        beacon.setPosition(Math.floor(x-4),Math.floor(y-4));
        progress.setRect(Math.min(152,streak*6),2,0xffbc72);
    },
    pointer(px,py,down) { if (down) bar = Math.max(16,Math.min(144,px)); }
};
