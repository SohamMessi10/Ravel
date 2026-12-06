
'use strict';
// Ravel replay viewer. Shows cells of the embedded ravel-run outputs; it computes no metric of its own.
// The only derived numbers are ask minus bid (labelled as such) and nanoseconds shown as milliseconds.
(function () {
  const data = JSON.parse(document.getElementById('ravel-data').textContent);
  const strings = data.strings;
  const SVG = 'http://www.w3.org/2000/svg';
  const POLICY_NAMES = {
    naive: 'Naive', gap_aware: 'Gap-aware', retransmit: 'Retransmit', snapshot_replay: 'Snapshot + replay'
  };

  const byId = (id) => document.getElementById(id);
  const ui = {
    scenario: byId('scenario'), delay: byId('delay'), delayValue: byId('delay-value'),
    back: byId('back'), play: byId('play'), forward: byId('forward'),
    scrub: byId('scrub'), scrubValue: byId('scrub-value'), info: byId('scenario-info'),
    timeline: byId('timeline'), cursorTime: byId('cursor-time'), books: byId('books'),
    rows: byId('rows'), summary: byId('summary'), provenance: byId('provenance')
  };

  function node(tag, className, text) {
    const n = document.createElement(tag);
    if (className) n.className = className;
    if (text !== undefined) n.textContent = text;
    return n;
  }
  function svg(tag, attrs, text) {
    const n = document.createElementNS(SVG, tag);
    for (const k of Object.keys(attrs)) n.setAttribute(k, String(attrs[k]));
    if (text !== undefined) n.textContent = text;
    return n;
  }
  function ms(ns) { return String(ns / 1e6) + ' ms'; }

  // CSV files are written by Ravel: no quoting, no commas inside cells. Line numbers count the header as 1.
  const csvCache = new Map();
  function csv(index) {
    if (!csvCache.has(index)) {
      const lines = strings[index].replace(/\n$/, '').split('\n');
      const header = lines[0].split(',');
      const rows = lines.slice(1).map(function (line, i) {
        const cells = line.split(',');
        const row = { line: line, number: i + 2 };
        header.forEach(function (h, j) { row[h] = cells[j]; });
        row.time = Number(row.time_ns);
        return row;
      });
      csvCache.set(index, rows);
    }
    return csvCache.get(index);
  }
  const jsonCache = new Map();
  function json(index) {
    if (!jsonCache.has(index)) jsonCache.set(index, JSON.parse(strings[index]));
    return jsonCache.get(index);
  }

  const state = { scenario: 0, run: 0, event: 0, time: null, timer: null };
  const scenario = () => data.scenarios[state.scenario];
  const run = () => scenario().runs[state.run];
  const policyNames = () => Object.keys(run().policies).sort(function (a, b) {
    return Object.keys(POLICY_NAMES).indexOf(a) - Object.keys(POLICY_NAMES).indexOf(b);
  });
  const trace = (p) => csv(run().policies[p].trace_csv);
  const summary = (p) => json(run().policies[p].summary_json);

  function eventTimes() {
    const set = new Set();
    for (const p of policyNames()) for (const row of trace(p)) set.add(row.time);
    return Array.from(set).sort(function (a, b) { return a - b; });
  }
  // The row in effect at time t: the last row with time <= t (docs/SEMANTICS.md: a row's state holds
  // from its time until the next row).
  function rowAt(rows, t) {
    let found = null;
    for (const row of rows) { if (row.time <= t) found = row; else break; }
    return found;
  }

  function fillScenarios() {
    data.scenarios.forEach(function (s, i) { ui.scenario.append(new Option(s.name, String(i))); });
    const canonical = data.scenarios.findIndex(function (s) { return s.name === 'canonical_lost_cancel'; });
    state.scenario = canonical >= 0 ? canonical : 0;
    ui.scenario.value = String(state.scenario);
  }

  function selectScenario() {
    const s = scenario();
    ui.delay.max = String(s.runs.length - 1);
    const own = s.runs.findIndex(function (r) { return r.snapshot_delay_ns === s.scenario_snapshot_delay_ns; });
    state.run = own >= 0 ? own : 0;
    ui.delay.value = String(state.run);
    state.event = 0;
    state.time = null;
    ui.info.textContent = s.scenario_file + ' (fnv1a64 ' + s.scenario_fnv1a64 + '), input ' + s.input_path +
      ' (fnv1a64 ' + s.input_fnv1a64 + '). Delivery times are simulated by Ravel.';
    selectRun();
  }

  function selectRun() {
    // Keep the cursor at the same time when the delay changes: the last event at or before it.
    const before = state.time;
    const s = scenario();
    const r = run();
    ui.delayValue.textContent = ms(r.snapshot_delay_ns) +
      (r.snapshot_delay_ns === s.scenario_snapshot_delay_ns ? ' (scenario file)' : '');
    const times = eventTimes();
    ui.scrub.max = String(times.length - 1);
    let index = 0;
    if (before !== null) times.forEach(function (t, i) { if (t <= before) index = i; });
    state.event = Math.min(index, times.length - 1);
    drawTimeline();
    drawSummary();
    render();
  }

  function unchangedByDelay(p) {
    const runs = scenario().runs;
    const first = runs[0].policies[p];
    return runs.every(function (r) {
      return r.policies[p].trace_csv === first.trace_csv && r.policies[p].summary_json === first.summary_json;
    });
  }

  function drawTimeline() {
    const names = policyNames();
    const times = eventTimes();
    const end = summary(names[0]).observation_end_ns;
    const start = Math.min(times[0], end);
    const left = 130, width = 840, rowH = 26, gap = 30, top = 8;
    const height = top + names.length * (rowH + gap) + 24;
    const x = function (t) { return left + (end > start ? (t - start) / (end - start) : 0) * width; };
    const root = svg('svg', { viewBox: '0 0 ' + (left + width + 10) + ' ' + height, role: 'img',
      'aria-label': 'State of each policy over time' });

    names.forEach(function (p, i) {
      const y = top + i * (rowH + gap);
      root.append(svg('text', { x: 0, y: y + rowH / 2 + 4 }, POLICY_NAMES[p] || p));
      const rows = trace(p);
      // Each row's state holds until the next row; rows followed by one at the same time hold for no time.
      // Consecutive intervals in the same state are drawn as one band naming its line range.
      const bands = [];
      rows.forEach(function (row, j) {
        const t1 = j + 1 < rows.length ? rows[j + 1].time : end;
        if (t1 <= row.time) return;
        const last = bands[bands.length - 1];
        if (last && last.state === row.state && last.t1 === row.time) { last.t1 = t1; last.lastLine = row.number; }
        else bands.push({ state: row.state, t0: row.time, t1: t1, firstLine: row.number, lastLine: row.number });
      });
      bands.forEach(function (b) {
        const rect = svg('rect', { x: x(b.t0), y: y, width: Math.max(x(b.t1) - x(b.t0), 0.5), height: rowH,
          class: 'st-' + b.state });
        rect.append(svg('title', {}, b.state + ' from ' + ms(b.t0) + ' to ' + ms(b.t1) + ' (trace.csv lines ' +
          b.firstLine + '–' + b.lastLine + ', each holding until the next row)'));
        root.append(rect);
      });
      const m = summary(p).run;
      const marks = [];
      if (m.first_wrong_ns !== null) marks.push([m.first_wrong_ns, 'first wrong', 'run.first_wrong_ns']);
      m.gaps.forEach(function (g, k) {
        if (g.detected_ns !== null) marks.push([g.detected_ns, 'gap detected', 'run.gaps[' + k + '].detected_ns']);
        if (g.trusted_ns !== null) marks.push([g.trusted_ns, 'resumed', 'run.gaps[' + k + '].trusted_ns']);
      });
      rows.forEach(function (row) {
        if (row.class === 'snapshot') marks.push([row.time, 'snapshot', 'trace.csv line ' + row.number]);
      });
      // Marks at the same time share one line and one label.
      const groups = [];
      marks.sort(function (a, b) { return a[0] - b[0]; }).forEach(function (mk) {
        const last = groups[groups.length - 1];
        if (last && last.time === mk[0]) { last.labels.push(mk[1]); last.sources.push(mk[2]); }
        else groups.push({ time: mk[0], labels: [mk[1]], sources: [mk[2]] });
      });
      groups.forEach(function (gr, k) {
        const mx = x(gr.time);
        const line = svg('line', { x1: mx, x2: mx, y1: y - 3, y2: y + rowH + 3, class: 'marker' });
        line.append(svg('title', {}, gr.labels.join(', ') + ' at ' + ms(gr.time) + ' (' + gr.sources.map(function (s) {
          return s.startsWith('trace') ? s : 'summary.json ' + s;
        }).join('; ') + ')'));
        root.append(line);
        root.append(svg('text', { x: mx + 2, y: y + rowH + 12 + (k % 2) * 10, class: 'marker-label' },
          gr.labels.join(', ')));
      });
    });
    const axisY = height - 6;
    root.append(svg('text', { x: left, y: axisY, class: 'axis' }, ms(start)));
    root.append(svg('text', { x: left + width, y: axisY, class: 'axis', 'text-anchor': 'end' },
      ms(end) + ' (observation end)'));
    const cursor = svg('line', { x1: left, x2: left, y1: 0, y2: height - 18, class: 'cursor', id: 'cursor' });
    root.append(cursor);
    // Clicking the chart moves the cursor to the last event at or before the clicked time.
    root.addEventListener('click', function (e) {
      const box = root.getBoundingClientRect();
      const px = (e.clientX - box.left) * (left + width + 10) / box.width;
      if (px < left) return;
      const t = start + (px - left) / width * (end - start);
      let index = 0;
      times.forEach(function (time, i) { if (time <= t) index = i; });
      stop();
      state.event = index;
      render();
    });
    ui.timeline.replaceChildren(root);
    ui.timeline.dataset.left = String(left);
    ui.timeline.dataset.width = String(width);
    ui.timeline.dataset.start = String(start);
    ui.timeline.dataset.end = String(end);
  }

  function drawSummary() {
    const names = policyNames();
    const head = node('tr');
    ['Policy', 'Wrong', 'Withheld', 'Latent', 'Correct', 'Gap outcome', 'Source'].forEach(function (h) {
      head.append(node('th', '', h));
    });
    const body = [head];
    names.forEach(function (p) {
      const m = summary(p).run;
      const tr = node('tr');
      tr.append(node('td', '', (POLICY_NAMES[p] || p) + (unchangedByDelay(p) ? ' (same at every delay)' : '')));
      [m.wrong_ns, m.withheld_ns, m.latent_ns, m.correct_ns].forEach(function (v) { tr.append(node('td', '', ms(v))); });
      tr.append(node('td', '', m.gaps.map(function (g) { return 'seq ' + g.seq + ': ' + g.outcome; }).join('; ') || 'no gap'));
      tr.append(node('td', '', 'summary.json run.*'));
      body.push(tr);
    });
    ui.summary.replaceChildren.apply(ui.summary, body);
  }

  function value(cell) { return cell === '' || cell === undefined ? 'none' : cell; }

  function book(title, stateName, fields, source) {
    const card = node('div', 'book');
    const h = node('h4', '', title);
    if (stateName) h.append(node('span', 'badge st-' + stateName, stateName.toLowerCase()));
    card.append(h);
    const dl = node('dl');
    fields.forEach(function (f) { dl.append(node('dt', '', f[0]), node('dd', '', f[1])); });
    card.append(dl);
    card.append(node('div', 'src', source));
    return card;
  }

  function spread(bid, ask) {
    return bid !== '' && ask !== '' && bid !== undefined && ask !== undefined
      ? String(Number(ask) - Number(bid)) + ' (ask − bid)' : 'undefined';
  }

  function render() {
    const times = eventTimes();
    state.event = Math.max(0, Math.min(state.event, times.length - 1));
    const t = times[state.event];
    state.time = t;
    ui.scrub.value = String(state.event);
    ui.scrubValue.textContent = (state.event + 1) + ' of ' + times.length;
    ui.cursorTime.textContent = ms(t);
    const d = ui.timeline.dataset;
    const cx = Number(d.left) + (Number(d.end) > Number(d.start)
      ? (t - Number(d.start)) / (Number(d.end) - Number(d.start)) : 0) * Number(d.width);
    const cursor = document.getElementById('cursor');
    if (cursor) { cursor.setAttribute('x1', String(cx)); cursor.setAttribute('x2', String(cx)); }

    const names = policyNames();
    const cards = [];
    const ref = rowAt(trace(names[0]), t);
    if (ref) {
      cards.push(book('Reference (source)', null, [
        ['bid', value(ref.ref_bid_ticks)], ['ask', value(ref.ref_ask_ticks)],
        ['spread', spread(ref.ref_bid_ticks, ref.ref_ask_ticks)], ['source seq', ref.source_seq]
      ], (POLICY_NAMES[names[0]] || names[0]) + ' trace.csv line ' + ref.number + ': ' + ref.line));
    }
    names.forEach(function (p) {
      const row = rowAt(trace(p), t);
      if (!row) return;
      const withheld = row.status === 'WITHHELD';
      cards.push(book(POLICY_NAMES[p] || p, row.state, [
        ['bid', withheld ? 'withheld' : value(row.bid_ticks)],
        ['ask', withheld ? 'withheld' : value(row.ask_ticks)],
        ['spread', withheld ? 'withheld' : spread(row.bid_ticks, row.ask_ticks)],
        ['status', row.status], ['applied / seen', row.applied + ' / ' + row.observed], ['action', row.action]
      ], 'trace.csv line ' + row.number + ': ' + row.line));
    });
    ui.books.replaceChildren.apply(ui.books, cards);

    const items = [];
    names.forEach(function (p) {
      trace(p).forEach(function (row) {
        if (row.time === t) items.push(node('li', '', (POLICY_NAMES[p] || p) + ', trace.csv line ' + row.number + ': ' + row.line));
      });
    });
    ui.rows.replaceChildren.apply(ui.rows, items);
  }

  function step(delta) { state.event += delta; render(); }
  function stop() {
    if (state.timer !== null) { clearInterval(state.timer); state.timer = null; }
    ui.play.textContent = 'Play';
  }
  function togglePlay() {
    if (state.timer !== null) { stop(); return; }
    if (state.event >= eventTimes().length - 1) state.event = 0;
    ui.play.textContent = 'Pause';
    state.timer = setInterval(function () {
      if (state.event >= eventTimes().length - 1) { stop(); return; }
      step(1);
    }, 450);
  }

  fillScenarios();
  ui.scenario.addEventListener('change', function () { stop(); state.scenario = Number(ui.scenario.value); selectScenario(); });
  ui.delay.addEventListener('input', function () { state.run = Number(ui.delay.value); selectRun(); });
  ui.scrub.addEventListener('input', function () { stop(); state.event = Number(ui.scrub.value); render(); });
  ui.back.addEventListener('click', function () { stop(); step(-1); });
  ui.forward.addEventListener('click', function () { stop(); step(1); });
  ui.play.addEventListener('click', togglePlay);
  document.addEventListener('keydown', function (e) {
    if (e.target instanceof HTMLSelectElement || e.target instanceof HTMLInputElement) return;
    // A focused button already acts on Space and Enter; handling them here too would act twice.
    if (e.target instanceof HTMLButtonElement && (e.key === ' ' || e.key === 'Enter')) return;
    if (e.key === 'ArrowLeft') { stop(); step(-1); e.preventDefault(); }
    else if (e.key === 'ArrowRight') { stop(); step(1); e.preventDefault(); }
    else if (e.key === ' ') { togglePlay(); e.preventDefault(); }
  });
  ui.provenance.textContent = 'Data: ravel-viewer-data at commit ' + data.git_commit + ', times in ' +
    data.units.time + ' shown as ms, prices in ' + data.units.price + '. Per-scenario hashes are shown under the controls.';
  selectScenario();
})();
