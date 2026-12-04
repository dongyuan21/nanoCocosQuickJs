// The pair is a child of the centered Canvas. Touch coordinates are stage-local.
globalThis.scene = {
    frame() {},
    pointer(x, y, down) {
        if (down) stage.nodes.pair.setPosition(x - stage.width / 2, y - stage.height / 2);
    }
};
