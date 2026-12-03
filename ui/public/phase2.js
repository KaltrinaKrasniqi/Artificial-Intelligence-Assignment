const form = document.querySelector('#queens-form');
const status = document.querySelector('#queens-status');
const metrics = document.querySelector('#queens-metrics');
const board = document.querySelector('#queens-board');
const comparison = document.querySelector('#queens-comparison');
const runs = document.querySelector('#queens-runs');
const heuristicOptions = ['h1', 'h2', 'h3'];
const preset = document.querySelector('#queens-preset');
const playback = document.querySelector('#queens-playback');
let solution = null;
let visibleRows = 0;
const playButton = document.querySelector('#queens-play');
let playing = null;
let previewRequest = 0;

async function json(url, options) {
  const response = await fetch(url, options);
  const data = await response.json();
  if (!response.ok) throw new Error(data.error);
  return data;
}

async function solve(preset, heuristic) {
  let job = await json('/api/solve', {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify({ problem: 'blocked-queens', preset, heuristic }),
  });
  while (job.state === 'running') {
    await new Promise((resolve) => setTimeout(resolve, 100));
    job = await json('/api/jobs/' + job.id);
  }
  return job.result;
}

function requireBoard(rows) {
  if (!Array.isArray(rows) || !rows.length) {
    throw new Error('Board data is unavailable. Restart the AI Lab server and rebuild blocked_n_queens.');
  }
}

function drawBoard(result) {
  const placements = new Set(result.placement);
  board.replaceChildren();
  for (const [rowIndex, row] of result.board.entries()) {
    const line = board.insertRow();
    for (const [columnIndex, value] of [...row].entries()) {
      const cell = line.insertCell();
      const occupied = placements.has(`queen(${rowIndex + 1},${columnIndex + 1}).`);
      const state = value === '#' ? 'Blocked' : occupied ? 'Queen' : 'Empty';
      cell.classList.toggle('blocked-cell', value === '#');
      cell.textContent = occupied ? '♛' : value === '#' ? '×' : '';
      cell.setAttribute('aria-label', `Row ${rowIndex + 1}, column ${columnIndex + 1}: ${state}`);
    }
  }
  board.hidden = !result.board.length;
  document.querySelector('#queens-legend').hidden = board.hidden;
  document.querySelector('#queens-board-size').textContent =
    result.board.length ? `${result.board.length} × ${result.board.length}` : '';
}

function setVisibleRows(count) {
  visibleRows = Math.max(0, Math.min(count, solution.placement.length));
  drawBoard({ ...solution, placement: solution.placement.slice(0, visibleRows) });
  document.querySelector('#queens-step').textContent =
    `${visibleRows} / ${solution.placement.length} rows`;
  playback.querySelector('[data-step="-1"]').disabled = visibleRows === 0;
  for (const button of playback.querySelectorAll('[data-step="1"], [data-step="all"]')) {
    button.disabled = visibleRows === solution.placement.length;
  }
}

function stopPlaying() {
  clearInterval(playing);
  playing = null;
  playButton.textContent = 'Play';
}

playButton.addEventListener('click', () => {
  if (playing !== null) {
    stopPlaying();
    return;
  }
  if (!solution) return;
  if (visibleRows === solution.placement.length) setVisibleRows(0);
  playButton.textContent = 'Pause';
  playing = setInterval(() => {
    setVisibleRows(visibleRows + 1);
    if (visibleRows === solution.placement.length) stopPlaying();
  }, 600);
});

playback.addEventListener('click', (event) => {
  const step = event.target.closest('[data-step]')?.dataset.step;
  if (!step || !solution) return;
  stopPlaying();
  setVisibleRows(step === 'all' ? solution.placement.length : visibleRows + Number(step));
});

async function loadPreview() {
  stopPlaying();
  const request = ++previewRequest;
  metrics.hidden = true;
  comparison.hidden = true;
  playback.hidden = true;
  solution = null;
  drawBoard({ board: [], placement: [] });
  status.textContent = 'Loading board…';
  try {
    const data = await json('/api/blocked-queens/' + preset.value);
    if (request !== previewRequest) return;
    requireBoard(data.board);
    drawBoard({ board: data.board, placement: [] });
    status.textContent = 'Ready to run';
  } catch (error) {
    if (request === previewRequest) status.textContent = error.message;
  }
}

preset.addEventListener('change', loadPreview);
loadPreview();

function showResult(result) {
  metrics.replaceChildren();
  for (const [label, value] of Object.entries(result.metrics)) {
    const term = document.createElement('dt');
    const count = document.createElement('dd');
    term.textContent = label;
    count.textContent = value;
    metrics.append(term, count);
  }
  metrics.hidden = !metrics.childElementCount;
  if (result.status === 'SOLVED') requireBoard(result.board);
  solution = result.placement.length ? result : null;
  playback.hidden = !solution;
  if (solution) setVisibleRows(solution.placement.length);
  else if (result.board?.length) drawBoard(result);
  status.textContent = result.message || (result.status === 'SOLVED' ? 'Solved' : result.status);
}

function compareRuns(results, presetLabel) {
  runs.replaceChildren();
  const peak = Math.max(1, ...results.map(([, result]) => result.metrics.Expanded ?? 0));
  for (const [heuristic, result] of results) {
    const row = runs.insertRow();
    const label = document.createElement('th');
    label.scope = 'row';
    label.textContent = heuristic.toUpperCase();
    row.append(label);
    row.insertCell().textContent = result.status;
    for (const metric of ['Generated', 'Expanded', 'Pruned', 'Solve time (ms)']) {
      const cell = row.insertCell();
      const value = result.metrics[metric];
      cell.textContent = value ?? '—';
      if (metric === 'Expanded' && value !== undefined) {
        const bar = document.createElement('meter');
        bar.max = peak;
        bar.value = value;
        bar.setAttribute('aria-label', `${heuristic.toUpperCase()} states expanded`);
        cell.append(bar);
      }
    }
  }
  document.querySelector('#queens-comparison-caption').textContent = presetLabel;
  comparison.hidden = false;
}

form.addEventListener('submit', async (event) => {
  event.preventDefault();
  stopPlaying();
  ++previewRequest;
  const heuristic = document.querySelector('#queens-heuristic').value;
  const choices = event.submitter?.value === 'compare' ? heuristicOptions : [heuristic];
  const controls = [...form.querySelectorAll('button, select')];
  for (const control of controls) control.disabled = true;
  metrics.hidden = true;
  playback.hidden = true;
  if (solution) drawBoard({ ...solution, placement: [] });
  solution = null;
  comparison.hidden = true;
  try {
    const results = [];
    for (const choice of choices) {
      status.textContent = `Running ${choice.toUpperCase()}…`;
      results.push([choice, await solve(preset.value, choice)]);
    }
    showResult(results.find(([choice]) => choice === heuristic)[1]);
    if (results.length > 1) compareRuns(results, preset.selectedOptions[0].textContent);
  } catch (error) {
    status.textContent = error.message;
  } finally {
    for (const control of controls) control.disabled = false;
  }
});
