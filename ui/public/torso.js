const graphs = {
  path: [[0, 1], [1, 2]],
  cycle: [[0, 1], [1, 2], [2, 3], [3, 4], [4, 0]],
  clique: Array.from({ length: 5 }, (_, a) =>
    Array.from({ length: 4 - a }, (_, b) => [a, a + b + 1])).flat(),
};
const form = document.querySelector('#torso-form');
const graph = document.querySelector('#torso-graph');
const status = document.querySelector('#torso-status');
const canvas = document.querySelector('#torso-canvas');
const ctx = canvas.getContext('2d');
const playback = document.querySelector('#torso-playback');
const play = document.querySelector('#torso-play');
const panel = document.querySelector('#torso-results');
const points = document.querySelector('#torso-points');
let point = null;
let step = 0;
let timer = null;

function stop() {
  clearInterval(timer);
  timer = null;
  play.textContent = 'Play';
}

function draw(index) {
  step = index;
  const edges = graphs[graph.value];
  const n = 1 + Math.max(...edges.flat());
  const original = new Set(edges.map(([a, b]) => [a, b].sort((x, y) => x - y).join(',')));
  const active = new Map(Array.from({ length: n }, (_, i) => [i, new Set()]));
  for (const [a, b] of edges) {
    active.get(a).add(b);
    active.get(b).add(a);
  }
  for (const vertex of point?.order.slice(0, step) ?? []) {
    const neighbors = active.get(vertex);
    active.delete(vertex);
    for (const a of neighbors) {
      active.get(a).delete(vertex);
      for (const b of neighbors) if (a !== b) active.get(a).add(b);
    }
  }

  const pos = (v) => {
    const angle = 2 * Math.PI * v / n - Math.PI / 2;
    return [220 + 130 * Math.cos(angle), 160 + 112 * Math.sin(angle)];
  };
  ctx.clearRect(0, 0, canvas.width, canvas.height);
  ctx.lineWidth = 3;
  for (const [a, neighbors] of active) {
    for (const b of neighbors) {
      if (a >= b) continue;
      const fill = !original.has(a + ',' + b);
      ctx.strokeStyle = fill ? '#aa3e3e' : '#7a9995';
      ctx.setLineDash(fill ? [6, 5] : []);
      ctx.beginPath();
      ctx.moveTo(...pos(a));
      ctx.lineTo(...pos(b));
      ctx.stroke();
    }
  }
  ctx.setLineDash([]);
  for (const v of active.keys()) {
    const [x, y] = pos(v);
    ctx.fillStyle = '#087f77';
    ctx.beginPath();
    ctx.arc(x, y, 17, 0, 2 * Math.PI);
    ctx.fill();
    ctx.fillStyle = 'white';
    ctx.font = 'bold 14px system-ui';
    ctx.textAlign = 'center';
    ctx.textBaseline = 'middle';
    ctx.fillText(v, x, y);
  }
  canvas.setAttribute('aria-label', 'Remaining vertices: ' + [...active.keys()].join(', '));
  if (point) {
    document.querySelector('#torso-step').textContent =
      step + ' removed · cut ' + point.cut + (step === point.cut ? ' · torso' : '');
    document.querySelector('#torso-prev').disabled = step === 0;
    document.querySelector('#torso-next').disabled = step === point.order.length - 1;
  }
}

function reset() {
  stop();
  point = null;
  playback.hidden = panel.hidden = true;
  draw(0);
}
graph.addEventListener('change', () => {
  reset();
  status.textContent = 'Ready to run';
});
play.addEventListener('click', () => {
  if (timer !== null) return stop();
  if (step === point.order.length - 1) draw(0);
  play.textContent = 'Pause';
  timer = setInterval(() => {
    draw(step + 1);
    if (step === point.order.length - 1) stop();
  }, 600);
});
for (const [id, next] of [['prev', () => step - 1], ['next', () => step + 1], ['cut', () => point.cut]]) {
  document.querySelector('#torso-' + id).addEventListener('click', () => {
    stop();
    draw(next());
  });
}
form.addEventListener('submit', async (event) => {
  event.preventDefault();
  reset();
  const controls = [...form.querySelectorAll('button, select, input')];
  const selected = document.querySelector('#torso-method').value;
  for (const control of controls) control.disabled = true;
  status.textContent = 'Evaluating orderings…';
  try {
    const response = await fetch('/api/torso', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({
        graph: graph.value, method: event.submitter?.value === 'compare' ? 'compare' : selected,
        budget: Number(document.querySelector('#torso-budget').value),
        seed: Number(document.querySelector('#torso-seed').value),
      }),
    });
    const data = await response.json();
    if (!response.ok) throw new Error(data.error);
    points.replaceChildren();
    const inspect = (candidate) => {
      stop();
      point = candidate;
      playback.hidden = false;
      draw(candidate.cut);
    };
    for (const experiment of data.experiments) {
      for (const candidate of experiment.front) {
        const row = points.insertRow();
        for (const value of [experiment.method, experiment.evaluations, candidate.size, candidate.width, candidate.cut]) {
          row.insertCell().textContent = value;
        }
        const button = document.createElement('button');
        button.type = 'button';
        button.className = 'small-button';
        button.textContent = candidate.order.join(' → ');
        button.addEventListener('click', () => inspect(candidate));
        row.insertCell().append(button);
      }
    }
    panel.hidden = false;
    inspect(data.experiments[0].front[0]);
    status.textContent = 'Select a Pareto point to replay its order.';
  } catch (error) {
    status.textContent = error.message;
  } finally {
    for (const control of controls) control.disabled = false;
  }
});
draw(0);
