// Harbour Tiles. Place the incoming piece and clear every filled 2 × 2 dock.
function newBoard() {
    const cells = Array(64).fill(0);
    const pieces = [[0], [0, 1], [0, 8], [0, 1, 8], [0, 8, 9]];
    let turn = 0;
    let score = 0;

    function shape() {
        return pieces[turn % pieces.length];
    }

    function fits(at) {
        return Number.isInteger(at) && at >= 0 && at < 64 && shape().every(offset =>
            at % 8 + offset % 8 < 8 && at + offset < 64 && cells[at + offset] === 0);
    }

    function place(at) {
        if (!fits(at)) return false;
        for (const offset of shape()) cells[at + offset] = 1;
        const cleared = new Set();
        for (let row = 0; row < 7; row++) {
            for (let col = 0; col < 7; col++) {
                const corner = row * 8 + col;
                const square = [corner, corner + 1, corner + 8, corner + 9];
                if (square.every(index => cells[index])) {
                    for (const index of square) cleared.add(index);
                }
            }
        }
        for (const index of cleared) cells[index] = 0;
        score += cleared.size;
        turn++;
        return true;
    }

    return { cells, fits, shape, place, score: () => score,
        finished: () => !cells.some((_, index) => fits(index)) };
}
