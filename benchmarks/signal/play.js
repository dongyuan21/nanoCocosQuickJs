if (new URLSearchParams(location.search).has('bench')) {
    let hash = 2166136261, frame = 0;
    const times = [];
    for (let batch=-3; batch<41; ++batch) {
        const start = performance.now();
        for (let i=0; i<80; ++i, ++frame) {
            if (frame%53===45) scene.pointer(75,40,true);
            if (frame%53===46) scene.pointer(75,40,false);
            scene.frame(1/60);
        }
        const elapsed = performance.now() - start;
        if (batch>=0) times.push(elapsed*1000/80);
        for (const pixel of pixels) hash = Math.imul(hash ^ pixel,16777619) >>> 0;
    }
    times.sort((a,b)=>a-b);
    const result = document.createElement('output');
    result.textContent = 'checksum='+hash+' batch_us_per_frame_p50='+times[20]+' p95='+times[38];
    document.body.append(result);
} else {
    for (const type of ['pointerdown','pointermove','pointerup','pointercancel']) {
        canvas.addEventListener(type,event=>{
            if (!event.isPrimary || (type==='pointermove' && !event.buttons)) return;
            if (type==='pointerdown') canvas.setPointerCapture(event.pointerId);
            const box = canvas.getBoundingClientRect();
            scene.pointer((event.clientX-box.left)*canvas.width/box.width,
                          (event.clientY-box.top)*canvas.height/box.height,
                          type==='pointerdown' || type==='pointermove');
        });
    }
    let last;
    function draw(now) {
        scene.frame(last===undefined ? 0 : Math.min(.1,(now-last)/1000));
        context.putImageData(frameImage,0,0);
        last=now;
        requestAnimationFrame(draw);
    }
    requestAnimationFrame(draw);
}
