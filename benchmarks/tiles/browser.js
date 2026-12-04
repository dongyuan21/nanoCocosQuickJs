let game = newBoard();
const byId = id => document.getElementById(id);
const board = byId('board');
for (let i = 0; i < 64; i++) {
    const cell = document.createElement('button');
    cell.type = 'button';
    cell.setAttribute('aria-label', (1 + (i >> 3)) + ' 行 ' + (1 + i % 8) + ' 列');
    cell.onclick = () => {
        if (game.place(i)) draw();
        else byId('status').textContent = game.finished() ? '无处可放，本局结束。' : '这里放不下。';
    };
    board.appendChild(cell);
}
function draw() {
    game.cells.forEach((filled, i) => board.children[i].classList.toggle('tile', !!filled));
    byId('score').value = game.score();
    byId('next').innerHTML = [0, 1, 8, 9].map(offset =>
        game.shape().includes(offset) ? '<i class="on"></i>' : '<i></i>').join('');
    byId('status').textContent = game.finished() ? '无处可放，本局结束。' : '';
}
byId('restart').onclick = () => { game = newBoard(); draw(); };
draw();
