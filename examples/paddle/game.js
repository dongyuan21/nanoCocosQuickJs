// Ferry Light. Steer the landing bar to return the moving beacon.
let bar = 80, x = 80, y = 27, vx = 36, vy = 48, streak = 0;
function reset() { x = 80; y = 27; vx = 36; vy = 48; streak = 0; }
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
        stage.rect(0,0,160,120,0x142939);
        for (let row = 0; row < 4; row++)
            for (let col = 0; col < 7; col++) stage.rect(10+col*22,16+row*22,1,1,0x476973);
        stage.rect(0,4,160,1,0x50898a);
        stage.rect(bar-16,103,32,4,0x63debf);
        stage.sprite('beacon',x-4,y-4);
        stage.rect(4,114,Math.min(152,streak*6),2,0xffbc72);
    },
    pointer(px,py,down) { if (down) bar = Math.max(16,Math.min(144,px)); }
};
