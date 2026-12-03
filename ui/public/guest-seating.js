const form = document.querySelector('#seating-form');
const preset = document.querySelector('#seating-preset');
const status = document.querySelector('#seating-status');
const counts = document.querySelector('#seating-formula');
const table = document.querySelector('#seating-tables');
const download = document.querySelector('#seating-download');
let downloadUrl;
const boards = document.querySelector('#seating-boards');
const legend = document.querySelector('#seating-legend');
const conflict = document.querySelector('#seating-conflict');
const playback = document.querySelector('#seating-playback');
const play = document.querySelector('#seating-play');
const tableDetails = document.querySelector('#seating-table-details');
const conflictTable = document.querySelector('#conflict-table');

function showTableConflict() {
  const table = conflictTable.value;
  document.querySelector('#conflict-attempt-table').textContent =
    'Table ' + table + ' is ruled out.';
  document.querySelector('#conflict-attempt-clause').textContent =
    '¬x(1,' + table + ') ∨ ¬x(3,' + table + ') = false';
}

conflictTable.addEventListener('change', showTableConflict);

let solution = null;
let visible = 0;
let timer = null;

function stopPlaying() {
  clearInterval(timer);
  timer = null;
  play.textContent = 'Play';
}

function drawTables(count) {
  visible = count;
  boards.replaceChildren();
  for (let index = 0; index < 10; index++) {
    const card = document.createElement('section');
    card.className = 'seating-board';
    const heading = document.createElement('h3');
    heading.textContent = 'Table ' + (index + 1);
    const seats = document.createElement('ul');
    seats.className = 'seating-seats';
    const guests = index < visible ? solution.tables[index] : [];
    let female = 0;
    for (let seat = 0; seat < 10; seat++) {
      const cell = document.createElement('li');
      const guest = guests[seat];
      if (guest !== undefined) {
        const category = solution.categories[guest - 1];
        if (category === 'F') female++;
        cell.classList.add('occupied-seat', 'seat-' + category.toLowerCase());
        cell.textContent = guest + ' ' + category;
        cell.setAttribute('aria-label', 'Guest ' + guest + ', category ' + category);
      } else {
        cell.textContent = '·';
        cell.setAttribute('aria-label', 'Unrevealed seat');
      }
      seats.append(cell);
    }
    const balance = document.createElement('p');
    balance.className = 'field-hint';
    if (guests.length) balance.textContent = 'F/M ' + female + '/' + (guests.length - female);
    card.append(heading, seats, balance);
    boards.append(card);
  }
  document.querySelector('#seating-step').textContent = visible + ' / 10 tables';
  playback.querySelector('[data-step="-1"]').disabled = visible === 0;
  for (const button of playback.querySelectorAll('[data-step="1"], [data-step="all"]')) {
    button.disabled = visible === 10;
  }
}

play.addEventListener('click', () => {
  if (timer !== null) {
    stopPlaying();
    return;
  }
  if (!solution) return;
  if (visible === 10) drawTables(0);
  play.textContent = 'Pause';
  timer = setInterval(() => {
    drawTables(visible + 1);
    if (visible === 10) stopPlaying();
  }, 600);
});

playback.addEventListener('click', (event) => {
  const step = event.target.closest('[data-step]')?.dataset.step;
  if (!step || !solution) return;
  stopPlaying();
  drawTables(step === 'all' ? 10 : Math.max(0, Math.min(10, visible + Number(step))));
});


function reset() {
  stopPlaying();
  solution = null;
  boards.hidden = false;
  legend.hidden = false;
  conflict.hidden = true;
  playback.hidden = true;
  tableDetails.hidden = true;
  tableDetails.open = false;
  drawTables(0);
  if (downloadUrl) URL.revokeObjectURL(downloadUrl);
  downloadUrl = null;
  download.hidden = true;
  counts.textContent = '';
  table.tBodies[0].replaceChildren();
  table.hidden = true;
  status.textContent = 'Ready to solve.';
  document.querySelector('#seating-constraints').textContent = preset.value === 'conflict'
    ? 'Guests 1 and 2, and guests 2 and 3 must sit together. Guests 1 and 3 must sit apart.'
    : 'Together: (1, 2), (2, 3), (21, 22). Apart: (1, 11), (2, 12), (21, 31).';
}
preset.addEventListener('change', reset);
reset();

form.addEventListener('submit', async (event) => {
  event.preventDefault();
  reset();
  const button = form.querySelector('button');
  button.disabled = preset.disabled = true;
  status.textContent = 'Generating the formula and solving…';
  try {
    const response = await fetch('/api/guest-seating', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ preset: preset.value }),
    });
    const result = await response.json();
    if (!response.ok) throw new Error(result.error);
    status.textContent = result.status === 'SAT'
      ? 'SAT · All 100 guests seated and validated.'
      : 'UNSAT · No valid seating exists for these constraints.';
    counts.textContent = `${result.variables.toLocaleString()} variables · ${result.clauses.toLocaleString()} clauses`;
    for (const [index, guests] of result.tables.entries()) {
      const row = table.tBodies[0].insertRow();
      const female = guests.filter((guest) => result.categories[guest - 1] === 'F').length;
      for (const value of [index + 1, guests.join(', '), `${female}/${guests.length - female}`]) {
        row.insertCell().textContent = value;
      }
    }
    const solved = result.status === 'SAT';
    table.hidden = tableDetails.hidden = !solved;
    boards.hidden = legend.hidden = !solved;
    conflict.hidden = solved;
    if (!solved) {
      conflictTable.value = '1';
      showTableConflict();
    }
    if (solved) {
      solution = result;
      playback.hidden = false;
      drawTables(10);
    }
    downloadUrl = URL.createObjectURL(new Blob([result.cnf], { type: 'text/plain' }));
    download.href = downloadUrl;
    download.download = `guest-seating-${preset.value}.cnf`;
    download.hidden = false;
  } catch (error) {
    status.textContent = error.message;
  } finally {
    button.disabled = preset.disabled = false;
  }
});
