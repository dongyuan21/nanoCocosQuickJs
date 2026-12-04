// Release to reveal the second marker. A drag controls the instance on the
// side where it began, including when the pointer crosses the center.
let dragging;
globalThis.scene = {
    frame() {},
    pointer(x, y, down) {
        if (!down) {
            stage.nodes.right.setVisible(true);
            dragging = undefined;
            return;
        }
        dragging ??= x < stage.width/2 ? stage.nodes.left : stage.nodes.right;
        dragging.setVisible(true).setPosition(x-stage.width/2,y-stage.height/2);
    }
};
