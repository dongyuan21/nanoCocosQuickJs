// CPU pixel surface shared by the playable H5 and the logical-frame benchmark.
const canvas = document.querySelector('canvas');
const context = canvas.getContext('2d', {alpha:false});
const {width,height} = canvas;
const frameImage = context.createImageData(width,height);
const pixels = new Uint32Array(frameImage.data.buffer);
globalThis.stage = {
    width, height,
    rect(x,y,w,h,rgb) {
        const rgba = 0xff000000 | (rgb >>> 16) | (rgb & 0xff00) | ((rgb & 255) << 16);
        const left = Math.max(0,Math.floor(x)), right = Math.min(width,Math.floor(x+w));
        const top = Math.max(0,Math.floor(y)), bottom = Math.min(height,Math.floor(y+h));
        if (right <= left || bottom <= top) return;
        if (left===0 && right===width) { pixels.fill(rgba,top*width,bottom*width); return; }
        for (let row=top; row<bottom; ++row) pixels.fill(rgba,row*width+left,row*width+right);
    },
    Rect: class {
        constructor(x,y,w,h) { Object.assign(this,{x,y,w,h}); }
        contains(x,y) { return x>=this.x && x<=this.x+this.w && y>=this.y && y<=this.y+this.h; }
    }
};
