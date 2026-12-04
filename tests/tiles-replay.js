const board = newBoard();
function expect(condition) {
    if (!condition) throw Error('Tile replay diverged');
}
expect(board.place(0));
expect(!board.place(0));
expect(!board.place(7));
expect(!board.place(-1) && !board.place(64));
expect(board.place(8));
expect(board.place(1) === false); // Its lower cell overlaps the last placement.
expect(board.place(2));
expect(board.place(3));
expect(board.place(16));
expect(board.score() === 4);
expect(board.place(1));
expect(board.score() === 8 && board.cells[0] === 0);
for (let moves = 0; moves < 100 && !board.finished(); moves++) {
    expect(board.place(board.cells.findIndex((_, index) => board.fits(index))));
}
