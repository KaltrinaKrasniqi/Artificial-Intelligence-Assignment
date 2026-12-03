import http from 'node:http';
import path from 'node:path';
import os from 'node:os';
import { fileURLToPath } from 'node:url';
import { readFile, access, mkdtemp, writeFile, rm, rmdir } from 'node:fs/promises';
import { execFile, spawn } from 'node:child_process';
import { promisify } from 'node:util';
import { randomUUID } from 'node:crypto';
import { requestArgs, parseOutput, examplesFromCpp, longRunStatus, readQueensBoard } from './solver-adapter.mjs';

const directory = path.dirname(fileURLToPath(import.meta.url));
const repositoryRoot = path.resolve(directory, '..');
const projectRoot = path.resolve(process.env.AI_PROJECT_ROOT || path.join(repositoryRoot, 'phase1'));
const longRunFolder =
  process.env.AI_LONG_RUN || path.resolve(process.env.AI_PROJECT_ROOT || repositoryRoot, '..', 'Ushtrime_IA', 'golf_dfs_unlimited');
const execFileAsync = promisify(execFile);
const binary = (root, program) =>
  path.join(root, 'bin', program + (process.platform === 'win32' ? '.exe' : ''));
const queensExecutable = () => binary(path.join(repositoryRoot, 'build'), 'blocked_n_queens');
const port = Number(process.env.PORT || 8787);
const jobs = new Map();
let active = null;
const staticFiles = new Map([
  ['/', 'index.html'],
  ['/phase2', 'phase2.html'],
  ['/phase2/guest-seating', 'guest-seating.html'],
  ['/guest-seating.js', 'guest-seating.js'],
  ['/phase2/killer-sudoku', 'killer-sudoku.html'],
  ['/killer-sudoku.js', 'killer-sudoku.js'],
  ['/phase2/torso', 'torso.html'],
  ['/torso.js', 'torso.js'],
  ['/phase2.js', 'phase2.js'],
  ['/search-trees', 'search-trees.html'],
  ['/search-trees.js', 'search-trees.js'],
  ['/search-trees.css', 'search-trees.css'],
  ['/styles.css', 'styles.css'],
  ['/assets/app.js', 'assets/app.js'],
]);
const types = {
  '.html': 'text/html; charset=utf-8',
  '.css': 'text/css; charset=utf-8',
  '.js': 'text/javascript; charset=utf-8',
};
function json(res, status, body) {
  res.writeHead(status, {
    'Content-Type': 'application/json; charset=utf-8',
    'Cache-Control': 'no-store',
  });
  res.end(JSON.stringify(body));
}
async function body(req) {
  if (!String(req.headers['content-type']).startsWith('application/json'))
    throw new Error('Use JSON.');
  let text = '';
  for await (const chunk of req) {
    text += chunk;
    if (text.length > 8192) throw new Error('Request is too large.');
  }
  return JSON.parse(text);
}
function publicJob(job) {
  const { child, ...data } = job;
  return data;
}
function validSeating(tables, instance) {
  if (tables.length !== 10 || tables.some((table) => table.length !== 10)) return false;
  const seats = new Map();
  for (const [index, table] of tables.entries()) {
    let female = 0;
    for (const guest of table) {
      if (!Number.isInteger(guest) || guest < 1 || guest > 100 || seats.has(guest)) return false;
      seats.set(guest, index);
      if (instance.categories[guest - 1] === 'F') female++;
    }
    if (female < 4 || female > 6) return false;
  }
  return instance.together.every(([a, b]) => seats.get(a) === seats.get(b)) &&
    instance.apart.every(([a, b]) => seats.get(a) !== seats.get(b));
}
const server = http.createServer(async (req, res) => {
  res.setHeader('X-Content-Type-Options', 'nosniff');
  res.setHeader(
    'Content-Security-Policy',
    "default-src 'self'; script-src 'self'; style-src 'self' 'unsafe-inline'; connect-src 'self'; img-src 'self' data:; object-src 'none'; frame-ancestors 'none'; base-uri 'none'",
  );
  if (![`127.0.0.1:${port}`, `localhost:${port}`].includes(req.headers.host))
    return json(res, 403, { error: 'Host not allowed.' });
  if (
    req.headers.origin &&
    ![`http://localhost:${port}`, `http://127.0.0.1:${port}`].includes(req.headers.origin)
  )
    return json(res, 403, { error: 'Origin not allowed.' });
  const url = new URL(req.url, 'http://localhost');
  try {
    if (req.method === 'GET' && url.pathname === '/api/meta') {
      const programs = await Promise.all(
        ['latin_square', 'sudoku', 'social_golfers'].map(async (name) => {
          try {
            await access(
              path.join(projectRoot, 'bin', name + (process.platform === 'win32' ? '.exe' : '')),
            );
            return true;
          } catch {
            return false;
          }
        }),
      );
      return json(res, 200, {
        ready: programs.every(Boolean),
        examples: await examplesFromCpp(projectRoot),
      });
    }
    if (req.method === 'GET' && url.pathname === '/api/long-run')
      return json(res, 200, await longRunStatus(longRunFolder));
    const preview = url.pathname.match(/^\/api\/blocked-queens\/(easy|medium|hard)$/);
    if (req.method === 'GET' && preview) {
      const executable = queensExecutable();
      try {
        const { stdout } = await execFileAsync(executable, ['--preset', preview[1], '--board-only'], {
          timeout: 5000,
          windowsHide: true,
        });
        return json(res, 200, { board: readQueensBoard(stdout) });
      } catch (error) {
        if (error.code !== 'ENOENT') throw error;
        return json(res, 503, {
          error: 'Build blocked_n_queens first using cmake --build build --target blocked_n_queens.',
        });
      }
    }
    if (req.method === 'POST' && url.pathname === '/api/torso') {
      const request = await body(req);
      const examples = {
        path: '0 1\n1 2\n',
        cycle: '0 1\n1 2\n2 3\n3 4\n4 0\n',
        clique: '0 1\n0 2\n0 3\n0 4\n1 2\n1 3\n1 4\n2 3\n2 4\n3 4\n',
      };
      const methods = ['min-fill', 'hill', 'anneal'];
      if (!Object.hasOwn(examples, request?.graph) ||
          ![...methods, 'compare'].includes(request.method) ||
          !Number.isInteger(request.budget) || request.budget < 1 || request.budget > 5000 ||
          !Number.isInteger(request.seed) || request.seed < 0 || request.seed > 4294967295) {
        return json(res, 400, { error: 'Invalid graph, method, budget or seed.' });
      }
      const temp = await mkdtemp(path.join(os.tmpdir(), 'ai-torso-'));
      const input = path.join(temp, 'graph.txt');
      try {
        await writeFile(input, examples[request.graph]);
        const experiments = [];
        for (const method of request.method === 'compare' ? methods : [request.method]) {
          const executable = binary(path.join(repositoryRoot, 'build'), 'torso');
          const { stdout } = await execFileAsync(executable, [input, method, String(request.budget), String(request.seed)], {
            timeout: 5000, windowsHide: true,
          });
          const front = [...stdout.matchAll(/^Size: (\d+) Width: (\d+) Cut: (\d+) Order: ([\d ]+)\r?$/gm)]
            .map(([, size, width, cut, order]) => ({
              size: Number(size), width: Number(width), cut: Number(cut), order: order.trim().split(/\s+/).map(Number),
            }));
          const evaluations = Number(stdout.match(/^Evaluations: (\d+)\r?$/m)?.[1]);
          if (!front.length || !Number.isInteger(evaluations)) throw new Error('Unexpected Torso result.');
          experiments.push({ method, evaluations, front });
        }
        return json(res, 200, { experiments });
      } catch (error) {
        if (error.code === 'ENOENT') throw new Error('Build the torso target first.');
        if (error.killed) throw new Error('Torso exceeded the five-second time limit.');
        throw error;
      } finally {
        await rm(input, { force: true });
        await rmdir(temp);
      }
    }

    const killer = url.pathname.match(/^\/api\/killer-sudoku\/(example|conflict)$/);
    if (killer && (req.method === 'GET' || req.method === 'POST')) {
      const source = await readFile(path.join(repositoryRoot, 'phase2', 'killer_sudoku', 'example.txt'), 'utf8');
      const instance = killer[1] === 'conflict' ? source.replace(/^8(?= 1,1 1,2)/, '3') : source;
      const cages = instance.trim().split(/\r?\n/).map((line) => {
        const [sum, ...cells] = line.trim().split(/\s+/);
        return { sum: Number(sum), cells: cells.map((cell) => {
          const [r, c] = cell.split(',').map(Number);
          return (r - 1) * 9 + c - 1;
        }) };
      });
      if (req.method === 'GET') return json(res, 200, { cages });
      const temp = await mkdtemp(path.join(os.tmpdir(), 'ai-killer-'));
      const input = path.join(temp, 'instance.txt');
      try {
        await writeFile(input, instance);
        const { stdout } = await execFileAsync(binary(path.join(repositoryRoot, 'build'), 'killer_sudoku'), [input], {
          timeout: 15000, windowsHide: true,
        });
        const lines = stdout.trim().split(/\r?\n/);
        const status = lines[0].slice('Status: '.length);
        if (!['SOLVED', 'UNSAT'].includes(status)) throw new Error('Unexpected Killer Sudoku result.');
        const grid = status === 'SOLVED'
          ? lines.slice(1, 10).flatMap((line) => line.trim().split(/\s+/).map(Number))
          : [];
        if (status === 'SOLVED' && (grid.length !== 81 || !lines.includes('Validation: PASS'))) {
          throw new Error('The result failed validation.');
        }
        return json(res, 200, {
          cages, status, grid,
          nodes: Number(lines.find((line) => line.startsWith('Nodes: '))?.slice(7)),
          backtracks: Number(lines.find((line) => line.startsWith('Backtracks: '))?.slice(12)),
        });
      } catch (error) {
        if (error.code === 'ENOENT') throw new Error('Build the killer_sudoku target first.');
        if (error.killed) throw new Error('Killer Sudoku exceeded the 15-second time limit.');
        throw error;
      } finally {
        await rm(input, { force: true });
        await rmdir(temp);
      }
    }

    if (req.method === 'POST' && url.pathname === '/api/guest-seating') {
      const request = await body(req);
      if (!['example', 'conflict'].includes(request?.preset)) {
        return json(res, 400, { error: 'Instance not allowed.' });
      }
      const solverDir = path.join(repositoryRoot, 'phase2', 'guest_seating');
      const instance = JSON.parse(await readFile(path.join(solverDir, 'example.json'), 'utf8'));
      if (request.preset === 'conflict') instance.apart.push([1, 3]);
      const temp = await mkdtemp(path.join(os.tmpdir(), 'ai-seating-'));
      try {
        const input = path.join(temp, 'instance.json');
        const output = path.join(temp, 'instance.cnf');
        await writeFile(input, JSON.stringify(instance));
        await execFileAsync(binary(path.join(repositoryRoot, 'build'), 'guest_seating'), [input, output], {
          timeout: 10000, windowsHide: true,
        }).catch(() => { throw new Error('Could not generate CNF. Build the guest_seating target first.'); });
        const { stdout } = await execFileAsync('python', [path.join(directory, 'guest-seating-solver.py'), output], {
          timeout: 15000, windowsHide: true,
        }).catch((error) => {
          if (error.killed) throw new Error('CaDiCaL exceeded the 15-second time limit.');
          throw new Error('Could not start CaDiCaL. Install python-sat with python -m pip install python-sat.');
        });
        const result = JSON.parse(stdout);
        if (result.status === 'SAT' && !validSeating(result.tables, instance)) {
          throw new Error('The solver result failed seating validation.');
        }
        const cnf = await readFile(output, 'ascii');
        const [, variables, clauses] = cnf.match(/^p cnf (\d+) (\d+)/).map(Number);
        return json(res, 200, { ...result, variables, clauses, cnf, categories: instance.categories });
      } finally {
        await Promise.all(['instance.json', 'instance.cnf'].map((name) => rm(path.join(temp, name), { force: true })));
        await rmdir(temp);
      }
    }
    if (req.method === 'POST' && url.pathname === '/api/solve') {
      if (active) return json(res, 409, { error: 'A UI experiment is already running.' });
      const request = await body(req),
        spec = requestArgs(request);
      const phase2 = spec.model === 'blocked-queens';
      const executable = phase2 ? queensExecutable() : binary(projectRoot, spec.program);
      try {
        await access(executable);
      } catch (error) {
        if (phase2 && error.code === 'ENOENT') {
          return json(res, 503, {
            error: 'Build blocked_n_queens first using cmake --build build --target blocked_n_queens.',
          });
        }
        throw error;
      }
      const job = {
        id: randomUUID(),
        state: 'running',
        request,
        model: spec.model,
        started: Date.now(),
        result: null,
      };
      jobs.set(job.id, job);
      active = job.id;
      while (jobs.size > 20) {
        const oldest = jobs.keys().next().value;
        if (oldest === active) break;
        jobs.delete(oldest);
      }
      let stdout = '',
        stderr = '',
        reason = null;
      const child = spawn(executable, spec.args, {
        shell: false,
        windowsHide: true,
        cwd: phase2 ? repositoryRoot : projectRoot,
        stdio: ['ignore', 'pipe', 'pipe'],
      });
      job.child = child;
      const timer = setTimeout(() => {
        reason = 'The UI time limit was reached. Search stopped without a conclusion.';
        child.kill();
      }, spec.seconds * 1000);
      const collect = (which, chunk) => {
        if (which === 'out') stdout += chunk.toString();
        else stderr += chunk.toString();
        if (stdout.length + stderr.length > 512000) {
          reason = 'Program output exceeded the UI limit.';
          child.kill();
        }
      };
      child.stdout.on('data', (chunk) => collect('out', chunk));
      child.stderr.on('data', (chunk) => collect('err', chunk));
      child.on('error', (error) => {
        reason = `Could not start the program: ${error.message}`;
      });
      child.on('close', (code) => {
        clearTimeout(timer);
        job.result = parseOutput(
          stdout,
          stderr,
          code,
          request,
          spec.model,
          job.cancelled ? 'The experiment was stopped by the user.' : reason,
        );
        job.state = 'complete';
        job.finished = Date.now();
        delete job.child;
        if (active === job.id) active = null;
      });
      return json(res, 202, publicJob(job));
    }
    const match = url.pathname.match(/^\/api\/jobs\/([a-f0-9-]+)(\/cancel)?$/);
    if (match) {
      const job = jobs.get(match[1]);
      if (!job) return json(res, 404, { error: 'Experiment not found.' });
      if (req.method === 'POST' && match[2]) {
        job.cancelled = true;
        job.child?.kill();
        return json(res, 200, { ok: true });
      }
      if (req.method === 'GET' && !match[2]) return json(res, 200, publicJob(job));
    }

    // Explicit files only: recorded tree data, with no search execution.
    const treeDownloads = new Map([
      ['/search-tree-data/puzzle.json', ['puzzle-report-trace.json', 'application/json']],
      ['/search-tree-data/river.json', ['river-report-trace.json', 'application/json']],
      ['/search-tree-data/workforce.json', ['workforce-report-trace.json', 'application/json']],
    ]);
    if (req.method === 'GET' && treeDownloads.has(url.pathname)) {
      const [file, type] = treeDownloads.get(url.pathname);
      const data = await readFile(path.join(projectRoot, 'search_trees', 'generated', file));
      res.writeHead(200, { 'Content-Type': type, 'Cache-Control': 'no-store', });
      return res.end(data);
    }
    if (req.method === 'GET' && staticFiles.has(url.pathname)) {
      const file = staticFiles.get(url.pathname),
        data = await readFile(path.join(directory, 'public', file));
      res.writeHead(200, {
        'Content-Type': types[path.extname(file)],
        'Cache-Control': 'no-store',
      });
      return res.end(data);
    }
    json(res, 404, { error: 'Not found.' });
  } catch (error) {
    json(res, 400, { error: error.message || 'Invalid request.' });
  }
});
server.listen(port, '127.0.0.1', () => console.log(`AI Lab: http://127.0.0.1:${port}`));
for (const signal of ['SIGINT', 'SIGTERM'])
  process.on(signal, () => {
    for (const job of jobs.values()) job.child?.kill();
    server.close(() => process.exit(0));
  });
