import { PNG } from 'pngjs';

// Each repeated pixel takes five bytes (count + RGBA). Keep raw RGBA
// whenever it is smaller. Decoding happens once, when the scene loads.
export function packSprites(entries) {
    if (entries.length > 255) throw Error('at most 255 sprites per package');
    const parts = [Buffer.from([entries.length])];
    let totalPixels = 0;
    for (const [name, png] of entries) {
        if (!/^[A-Za-z0-9_-]{1,63}$/.test(name)) throw Error('invalid sprite name: '+ name);
        if (png.length < 24) throw Error('truncated PNG: ' + name);
        const width = png.readUInt32BE(16), height = png.readUInt32BE(20);
        totalPixels += width * height;
        if (!width || !height || width > 1024 || height > 1024 || totalPixels > 4194304)
            throw Error('sprite dimensions exceed limits: ' + name);
        const {data} = PNG.sync.read(png);
        const runs = Buffer.alloc(data.length + Math.ceil(data.length / 4));
        let offset = 0;
        for (let start = 0; start < data.length;) {
            const color = data.readUInt32LE(start);
            let end = start + 4;
            while (end < data.length && end-start < 255*4 && data.readUInt32LE(end) === color) end += 4;
            runs[offset++] = (end-start)/4;
            runs.writeUInt32LE(color,offset); offset += 4;
            start = end;
        }
        const packed = offset < data.length ? runs.subarray(0,offset) : data;
        const header = Buffer.alloc(10);
        header[0] = name.length;
        header[1] = packed !== data ? 1 : 0;
        header.writeUInt16LE(width,2); header.writeUInt16LE(height,4);
        header.writeUInt32LE(packed.length,6);
        parts.push(header,Buffer.from(name),packed);
    }
    return Buffer.concat(parts);
}
