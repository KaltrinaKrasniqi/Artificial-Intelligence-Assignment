const form = document.querySelector('#killer-form');
const preset = document.querySelector('#killer-preset');
const status = document.querySelector('#killer-status');
const board = document.querySelector('#killer-board');
const stats = document.querySelector('#killer-stats');
const proof = document.querySelector('#killer-conflict');
const playback = document.querySelector('#killer-playback');
const play = document.querySelector('#killer-play');
let puzzle;
let visible = 0;
let timer = null;
let requestId = 0;

function stopPlaying() {
  clearInterval(timer);
  timer = null;
  play.textContent = 'Play';
}

function findRowConflict(cages) {
  for (let row = 0; row < 9; row++) {
    const rowCages = cages.filter((cage) => cage.cells.every((cell) => Math.floor(cell / 9) === row))
      .sort((a, b) => Math.min(...a.cells) - Math.min(...b.cells));
    if (rowCages.reduce((size, cage) => size + cage.cells.length, 0) !== 9) continue;
    const total = rowCages.reduce((sum, cage) => sum + cage.sum, 0);
    if (total !== 45) return { row, cages: rowCages, total };
  }
  return null;
}

function showConflict(conflict) {
  proof.hidden = !conflict;
  if (!conflict) return;

  const { row, cages, total } = conflict;
  document.querySelector('#killer-conflict-row').textContent = 'Row ' + (row + 1);
  const list = document.querySelector('#killer-conflict-cages');
  list.replaceChildren();
  for (const cage of cages) {
    const entry = document.createElement('li');
    const columns = cage.cells.map((cell) => cell % 9 + 1).sort((a, b) => a - b);
    entry.textContent = 'Columns ' + columns.join(', ') + ' → target ' + cage.sum;
    list.append(entry);
  }
  document.querySelector('#killer-conflict-total').textContent =
    cages.map((cage) => cage.sum).join(' + ') + ' = ' + total;
  document.querySelector('#killer-conflict-difference').textContent =
    total + ' ≠ 45. These constraints cannot both hold.';
}

function draw(rows) {
  visible = rows;
  board.replaceChildren();
  const ids = Array(81);
  const labels = new Map();
  for (const [id, cage] of puzzle.cages.entries()) {
    for (const cell of cage.cells) ids[cell] = id;
    labels.set(Math.min(...cage.cells), cage.sum);
  }
  for (let r = 0; r < 9; r++) {
    const row = board.insertRow();
    row.classList.toggle('killer-conflict-row', puzzle.conflict?.row === r);
    for (let c = 0; c < 9; c++) {
      const index = r * 9 + c;
      const cell = row.insertCell();
      const cage = puzzle.cages[ids[index]];
      const edge = (name, condition) => cell.classList.toggle('cage-' + name, condition);
      edge('top', r === 0 || ids[index - 9] !== ids[index]);
      edge('bottom', r === 8 || ids[index + 9] !== ids[index]);
      edge('left', c === 0 || ids[index - 1] !== ids[index]);
      edge('right', c === 8 || ids[index + 1] !== ids[index]);
      cell.classList.toggle('cage-alt', ids[index] % 2 === 1);
      if (labels.has(index)) {
        const sum = document.createElement('small');
        sum.textContent = labels.get(index);
        cell.append(sum);
      }
      const digit = r < visible ? puzzle.grid[index] : '';
      if (digit) cell.append(String(digit));
      cell.setAttribute('aria-label', `Row ${r + 1}, column ${c + 1}, cage sum ${cage.sum}${digit ? ', digit ' + digit : ''}`);
    }
  }
  document.querySelector('#killer-step').textContent = visible + ' / 9 rows';
  playback.querySelector('[data-step="-1"]').disabled = visible === 0;
  for (const button of playback.querySelectorAll('[data-step="1"], [data-step="all"]')) {
    button.disabled = visible === 9;
  }
}

async function request(solve) {
  const id = ++requestId;
  stopPlaying();
  const button = form.querySelector('button');
  button.disabled = true;
  preset.disabled = solve;
  playback.hidden = stats.hidden = proof.hidden = true;
  if (puzzle) puzzle.conflict = null;
  if (solve && puzzle) draw(0);
  else board.replaceChildren();
  status.textContent = solve ? 'Solving…' : 'Loading board…';
  const selected = preset.value;
  try {
    const response = await fetch('/api/killer-sudoku/' + selected, { method: solve ? 'POST' : 'GET' });
    const result = await response.json();
    if (id !== requestId) return;
    if (!response.ok) throw new Error(result.error);
    puzzle = result;
    puzzle.conflict = result.status === 'UNSAT' ? findRowConflict(result.cages) : null;
    showConflict(puzzle.conflict);
    draw(result.status === 'SOLVED' ? 9 : 0);
    playback.hidden = result.status !== 'SOLVED';
    status.textContent = result.status === 'SOLVED' ? 'Solved · All constraints validated' :
      result.status === 'UNSAT' ? 'UNSAT · No grid satisfies all the constraints.' : 'Ready to solve';
    if (solve) {
      stats.textContent = `${result.nodes} search states · ${result.backtracks} rejected states`;
      stats.hidden = false;
    }
  } catch (error) {
    if (id === requestId) status.textContent = error.message;
  } finally {
    if (id === requestId) button.disabled = preset.disabled = false;
  }
}
preset.addEventListener('change', () => request(false));
form.addEventListener('submit', (event) => {
  event.preventDefault();
  request(true);
});
play.addEventListener('click', () => {
  if (timer !== null) return stopPlaying();
  if (visible === 9) draw(0);
  play.textContent = 'Pause';
  timer = setInterval(() => {
    draw(visible + 1);
    if (visible === 9) stopPlaying();
  }, 600);
});
playback.addEventListener('click', (event) => {
  const step = event.target.closest('[data-step]')?.dataset.step;
  if (!step) return;
  stopPlaying();
  draw(step === 'all' ? 9 : Math.max(0, Math.min(9, visible + Number(step))));
});
request(false);
