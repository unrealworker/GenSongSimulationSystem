const topologyPayload = {
  memberVar_0: [
    { conveyorCode: 10020, nextConveyorCodes: [1020], conveyorType: "Entry" },
    { conveyorCode: 1001, nextConveyorCodes: [1002], conveyorType: "Exit" },
    { conveyorCode: 1002, nextConveyorCodes: [1001, 1003], conveyorType: "Normal" },
    { conveyorCode: 1003, nextConveyorCodes: [1002, 1004], conveyorType: "Normal" },
    { conveyorCode: 1004, nextConveyorCodes: [1003, 1005, 1011], conveyorType: "Normal" },
    { conveyorCode: 1005, nextConveyorCodes: [1004, 1006, 1015], conveyorType: "Normal" },
    { conveyorCode: 1006, nextConveyorCodes: [1005, 1017, 10010], conveyorType: "Normal" },
    { conveyorCode: 10010, nextConveyorCodes: [1006], conveyorType: "Entry" },
    { conveyorCode: 1007, nextConveyorCodes: [1008], conveyorType: "Exit" },
    { conveyorCode: 1008, nextConveyorCodes: [1007, 1009, 1016], conveyorType: "Normal" },
    { conveyorCode: 1009, nextConveyorCodes: [1008, 1019, 1020], conveyorType: "Normal" },
    { conveyorCode: 1020, nextConveyorCodes: [1009, 10020], conveyorType: "Normal" },
    { conveyorCode: 1015, nextConveyorCodes: [1005, 1014], conveyorType: "Normal" },
    { conveyorCode: 1014, nextConveyorCodes: [1013, 1015, 1016], conveyorType: "Normal" },
    { conveyorCode: 1016, nextConveyorCodes: [1008, 1014], conveyorType: "Normal" },
    { conveyorCode: 1011, nextConveyorCodes: [1004, 1012], conveyorType: "Normal" },
    { conveyorCode: 1012, nextConveyorCodes: [1011, 1013], conveyorType: "Normal" },
    { conveyorCode: 1017, nextConveyorCodes: [1006, 1018], conveyorType: "Normal" },
    { conveyorCode: 1018, nextConveyorCodes: [1017, 1019], conveyorType: "Normal" },
    { conveyorCode: 1019, nextConveyorCodes: [1009, 1018], conveyorType: "Normal" },
    { conveyorCode: 1013, nextConveyorCodes: [1012, 1014], conveyorType: "Normal" }
  ]
};

const positions = {
  1001: [70, 80],
  1002: [160, 80],
  1003: [250, 80],
  1004: [340, 80],
  1005: [430, 80],
  1006: [520, 80],
  10010: [610, 80],
  1011: [340, 180],
  1012: [340, 280],
  1013: [430, 280],
  1014: [520, 280],
  1015: [430, 180],
  1016: [690, 280],
  1008: [780, 280],
  1007: [870, 280],
  1017: [520, 180],
  1018: [610, 180],
  1019: [700, 180],
  1009: [790, 180],
  1020: [880, 180],
  10020: [970, 180]
};

const state = {
  uploaded: false,
  nodes: new Map(),
  entries: [],
  exits: [],
  occupancy: new Map(),
  reserved: new Map(),
  tasks: new Map(),
  materials: new Map(),
  logs: [],
  selectedTaskId: "",
  sequence: 1,
  autoTimer: null,
  animationFrame: null,
  paused: false
};

const dom = {
  svg: document.getElementById("mapSvg"),
  summary: document.getElementById("summaryText"),
  entrySelect: document.getElementById("entrySelect"),
  exitSelect: document.getElementById("exitSelect"),
  priorityInput: document.getElementById("priorityInput"),
  speedMultiplierInput: document.getElementById("speedMultiplierInput"),
  taskList: document.getElementById("taskList"),
  occupancyList: document.getElementById("occupancyList"),
  logList: document.getElementById("logList")
};

const svgNS = "http://www.w3.org/2000/svg";
const BASE_DISPATCH_INTERVAL_MS = 1000;
const BASE_MOVE_ANIMATION_MS = 900;
const MIN_DISPATCH_INTERVAL_MS = 50;
const MIN_MOVE_ANIMATION_MS = 50;

document.getElementById("uploadTopologyBtn").addEventListener("click", uploadTopology);
document.getElementById("submitTaskBtn").addEventListener("click", () => submitTask());
document.getElementById("submitBatchBtn").addEventListener("click", () => {
  submitTask();
  submitTask();
  submitTask();
});
document.getElementById("confirmEntryBtn").addEventListener("click", confirmEntryPut);
document.getElementById("confirmExitBtn").addEventListener("click", confirmFirstExitPickup);
document.getElementById("pauseAllBtn").addEventListener("click", pauseAllTasks);
document.getElementById("resumeAllBtn").addEventListener("click", resumeAllTasks);
document.getElementById("clearTaskBtn").addEventListener("click", clearSelectedTask);
document.getElementById("clearAllBtn").addEventListener("click", clearAllTasks);
document.getElementById("resetBtn").addEventListener("click", resetAll);
dom.speedMultiplierInput.addEventListener("change", restartAutoTimerIfNeeded);

uploadTopology();

function uploadTopology() {
  stopAutoDispatch(false);
  state.nodes.clear();
  state.entries = [];
  state.exits = [];
  state.occupancy.clear();
  state.reserved.clear();
  state.tasks.clear();
  state.materials.clear();
  state.logs = [];
  state.selectedTaskId = "";
  state.sequence = 1;
  state.paused = false;

  for (const node of topologyPayload.memberVar_0) {
    state.nodes.set(node.conveyorCode, {
      code: node.conveyorCode,
      next: [...node.nextConveyorCodes],
      type: node.conveyorType
    });
    if (node.conveyorType === "Entry") state.entries.push(node.conveyorCode);
    if (node.conveyorType === "Exit") state.exits.push(node.conveyorCode);
  }

  fillSelect(dom.entrySelect, state.entries);
  fillSelect(dom.exitSelect, ["自动", ...state.exits]);
  log(`拓扑已上传：${state.nodes.size} 段输送线，入口 ${state.entries.join(", ")}，出口 ${state.exits.join(", ")}`);
  state.uploaded = true;
  render();
}

function fillSelect(select, values) {
  select.innerHTML = "";
  for (const value of values) {
    const option = document.createElement("option");
    option.value = value === "自动" ? "0" : String(value);
    option.textContent = value;
    select.appendChild(option);
  }
}

function submitTask() {
  if (!state.uploaded) return;
  const id = `WCS-${String(state.sequence++).padStart(4, "0")}`;
  const targetExit = Number(dom.exitSelect.value);
  const priority = Number(dom.priorityInput.value || 0);
  state.tasks.set(id, {
    id,
    state: "WaitingEntryPut",
    entry: 0,
    targetExit,
    priority,
    createdAt: performance.now(),
    blockReason: ""
  });
  state.selectedTaskId = id;
  log(`下发出库任务 ${id}，目标出口：${targetExit || "自动选择"}`);
  render();
}

function confirmEntryPut() {
  const task = getSelectedOrFirstTask(task => task.state === "WaitingEntryPut");
  if (!task) {
    log("没有等待入口放货确认的任务");
    return;
  }

  const entry = Number(dom.entrySelect.value);
  if (state.occupancy.has(entry)) {
    task.blockReason = `入口 ${entry} 被 ${state.occupancy.get(entry)} 占用`;
    log(`${task.id} 入口确认失败：${task.blockReason}`);
    render();
    return;
  }

  const result = chooseBestExit(entry, task.targetExit);
  if (!result) {
    task.blockReason = `入口 ${entry} 无法到达可用出口`;
    log(`${task.id} 入口确认失败：${task.blockReason}`);
    render();
    return;
  }

  task.entry = entry;
  task.targetExit = result.exit;
  task.path = result.path;
  task.state = "Active";
  task.blockReason = "";
  state.materials.set(task.id, {
    taskId: task.id,
    current: entry,
    previous: entry,
    pending: 0,
    targetExit: result.exit,
    path: result.path,
    pathIndex: 0,
    moveStartedAt: 0,
    moveDurationMs: 0,
    state: "OnConveyor"
  });
  state.occupancy.set(entry, task.id);
  log(`${task.id} 确认入口 ${entry}，选择出口 ${result.exit}，路径 ${result.path.join(" -> ")}`);
  broadcastPositions();
  startAutoDispatch();
  render();
}

function dispatch() {
  const now = performance.now();
  let movedAny = false;
  const materials = [...state.materials.values()]
    .filter(material => material.state !== "Completed")
    .sort((a, b) => {
      const taskA = state.tasks.get(a.taskId);
      const taskB = state.tasks.get(b.taskId);
      if (taskA.priority !== taskB.priority) return taskB.priority - taskA.priority;
      return taskA.createdAt - taskB.createdAt;
    });

  for (const material of materials) {
    const task = state.tasks.get(material.taskId);
    if (!task || task.state === "Completed" || task.state === "Cancelled") continue;
    if (isMaterialAnimating(material, now)) continue;

    if (material.current === material.targetExit) {
      if (material.state !== "WaitingExitPickup") {
        material.state = "WaitingExitPickup";
        task.state = "WaitingExitPickup";
        log(`OnMaterialArrivedExit：${task.id} 到达出口 ${material.targetExit}，等待取走`);
      }
      continue;
    }

    material.pathIndex = material.path.indexOf(material.current);
    const nextIndex = material.pathIndex + 1;
    const next = material.path[nextIndex];
    if (!next) continue;

    const occupiedBy = state.occupancy.get(next);
    const reservedBy = state.reserved.get(next);
    if ((occupiedBy && occupiedBy !== task.id) || (reservedBy && reservedBy !== task.id)) {
      task.blockReason = `等待前方输送线 ${next}，占用=${occupiedBy || "-"}，预约=${reservedBy || "-"}`;
      material.state = next === material.targetExit ? "BlockedByExit" : "BlockedByNextOccupied";
      log(`${task.id} 阻塞：${task.blockReason}`);
      continue;
    }

    const from = material.current;
    state.occupancy.delete(from);
    state.occupancy.set(next, task.id);
    material.previous = from;
    material.current = next;
    material.pending = 0;
    material.pathIndex = nextIndex;
    material.moveStartedAt = now;
    material.moveDurationMs = getMoveAnimationMs();
    material.state = "OnConveyor";
    task.state = "Active";
    task.blockReason = "";
    movedAny = true;
    log(`WCS Tick：${task.id} 从 ${from} 自动推进到 ${next}`);
  }

  broadcastPositions();
  if (movedAny) startAnimationLoop();
}

function confirmFirstExitPickup() {
  const material = [...state.materials.values()].find(item => item.state === "WaitingExitPickup");
  if (!material) {
    log("没有等待出口取走的物料");
    return;
  }

  const task = state.tasks.get(material.taskId);
  state.occupancy.delete(material.current);
  material.state = "Completed";
  task.state = "Completed";
  task.blockReason = "";
  log(`ConfirmPickupFromExit：${material.taskId} 出口 ${material.current} 已取走，任务完成`);
  dispatch();
  if (hasLiveMaterials()) {
    startAutoDispatch();
  } else {
    stopAutoDispatch();
  }
  render();
}

function pauseAllTasks() {
  state.paused = true;
  stopAutoDispatch(false);
  log("PauseAllTasks：全部任务已暂停，当前位置保持占用");
  render();
}

function resumeAllTasks() {
  if (!state.paused) {
    log("ResumeAllTasks：当前没有暂停");
    return;
  }

  state.paused = false;
  log("ResumeAllTasks：全部任务已继续，将从当前位置前进");
  startAutoDispatch();
  render();
}

function clearSelectedTask() {
  const taskId = state.selectedTaskId || [...state.tasks.keys()][0];
  if (!taskId || !state.tasks.has(taskId)) {
    log("ClearTask：没有可清除的选中任务");
    return;
  }

  clearTaskById(taskId);
  log(`ClearTask：${taskId} 已清除，占用已释放`);
  broadcastPositions();

  if (hasLiveMaterials() && !state.paused) {
    startAutoDispatch();
  } else if (!hasLiveMaterials()) {
    stopAutoDispatch(false);
  }

  render();
}

function clearAllTasks() {
  state.tasks.clear();
  state.materials.clear();
  state.occupancy.clear();
  state.reserved.clear();
  state.selectedTaskId = "";
  state.paused = false;
  stopAutoDispatch(false);
  log("ClearAllTasks：全部任务已清除，占用已释放");
  broadcastPositions();
  render();
}

function clearTaskById(taskId) {
  state.tasks.delete(taskId);
  state.materials.delete(taskId);

  for (const [code, occupiedBy] of [...state.occupancy.entries()]) {
    if (occupiedBy === taskId) state.occupancy.delete(code);
  }

  for (const [code, reservedBy] of [...state.reserved.entries()]) {
    if (reservedBy === taskId) state.reserved.delete(code);
  }

  if (state.selectedTaskId === taskId) {
    state.selectedTaskId = [...state.tasks.keys()][0] || "";
  }
}

function getDispatchSpeedMultiplier() {
  const value = Number(dom.speedMultiplierInput.value || 1);
  return Math.min(Math.max(value, 0.1), 10);
}

function getDispatchIntervalMs() {
  return Math.max(BASE_DISPATCH_INTERVAL_MS / getDispatchSpeedMultiplier(), MIN_DISPATCH_INTERVAL_MS);
}

function getMoveAnimationMs() {
  return Math.max(BASE_MOVE_ANIMATION_MS / getDispatchSpeedMultiplier(), MIN_MOVE_ANIMATION_MS);
}

function restartAutoTimerIfNeeded() {
  dom.speedMultiplierInput.value = getDispatchSpeedMultiplier().toFixed(1);

  if (!state.autoTimer) {
    render();
    return;
  }

  clearInterval(state.autoTimer);
  state.autoTimer = setInterval(runAutoDispatchTick, getDispatchIntervalMs());
  log(`调度倍率已更新：${getDispatchSpeedMultiplier().toFixed(1)}x，每 ${Math.round(getDispatchIntervalMs())}ms 推进一段`);
  render();
}

function startAutoDispatch() {
  if (state.autoTimer) return;
  if (state.paused) return;
  if (!hasLiveMaterials()) return;

  state.autoTimer = setInterval(runAutoDispatchTick, getDispatchIntervalMs());
  log(`自动调度已启动：倍率 ${getDispatchSpeedMultiplier().toFixed(1)}x，每 ${Math.round(getDispatchIntervalMs())}ms 推进一段`);
}

function stopAutoDispatch(announce = true) {
  if (!state.autoTimer) return;

  clearInterval(state.autoTimer);
  state.autoTimer = null;
  if (announce) {
    log("自动调度已停止：没有正在输送的物料");
  }
}

function runAutoDispatchTick() {
  if (state.paused) {
    stopAutoDispatch(false);
    render();
    return;
  }

  if (!hasLiveMaterials()) {
    stopAutoDispatch();
    render();
    return;
  }

  dispatch();
  render();
}

function hasLiveMaterials() {
  return [...state.materials.values()].some(material => material.state !== "Completed");
}

function resetAll() {
  if (state.autoTimer) {
    stopAutoDispatch(false);
  }
  if (state.animationFrame) {
    cancelAnimationFrame(state.animationFrame);
    state.animationFrame = null;
  }
  uploadTopology();
}

function chooseBestExit(entry, requestedExit) {
  if (requestedExit) {
    const path = buildPath(entry, requestedExit);
    return path ? { exit: requestedExit, path } : null;
  }

  let best = null;
  for (const exit of state.exits) {
    const path = buildPath(entry, exit);
    if (!path) continue;
    const score = scorePath(path, exit);
    if (!best || score < best.score || (score === best.score && exit < best.exit)) {
      best = { exit, path, score };
    }
  }
  return best;
}

function buildPath(start, target) {
  if (!state.nodes.has(start) || !state.nodes.has(target)) return null;
  const queue = [start];
  const previous = new Map([[start, start]]);

  while (queue.length) {
    const current = queue.shift();
    if (current === target) break;
    for (const next of state.nodes.get(current).next) {
      if (!previous.has(next)) {
        previous.set(next, current);
        queue.push(next);
      }
    }
  }

  if (!previous.has(target)) return null;
  const path = [];
  let cursor = target;
  while (cursor !== start) {
    path.push(cursor);
    cursor = previous.get(cursor);
  }
  path.push(start);
  return path.reverse();
}

function scorePath(path, exit) {
  return path.reduce((score, code) => {
    let nextScore = score + 1;
    if (state.occupancy.has(code)) nextScore += code === exit ? 10000 : 1000;
    if (state.reserved.has(code)) nextScore += 500;
    return nextScore;
  }, 0);
}

function getSelectedOrFirstTask(predicate) {
  const selected = state.tasks.get(state.selectedTaskId);
  if (selected && predicate(selected)) return selected;
  const next = [...state.tasks.values()].find(predicate);
  if (next) state.selectedTaskId = next.id;
  return next;
}

function render() {
  renderSvg(performance.now());
  renderTasks();
  renderOccupancy();
  renderLogs();
  const dispatchState = state.paused ? "已暂停" : (state.autoTimer ? "自动调度运行" : "等待入口确认");
  dom.summary.textContent = `${state.nodes.size} 段 | 任务 ${state.tasks.size} | 占用 ${state.occupancy.size} | 倍率 ${getDispatchSpeedMultiplier().toFixed(1)}x | ${dispatchState}`;
}

function broadcastPositions() {
  const positionsPayload = [...state.materials.values()]
    .filter(material => material.state !== "Completed")
    .map(material => {
      const nextIndex = material.path ? material.path.indexOf(material.current) + 1 : -1;
      return {
        taskId: material.taskId,
        previousConveyorCode: material.previous || 0,
        currentConveyorCode: material.current,
        nextConveyorCode: material.path && material.path[nextIndex] ? material.path[nextIndex] : 0,
        targetExitCode: material.targetExit,
        state: material.state
      };
    });

  if (positionsPayload.length) {
    log(`OnMaterialPositionsUpdated：${positionsPayload.map(item => `${item.taskId}@${item.currentConveyorCode}`).join(", ")}`);
  }
  render();
}

function renderSvg(now = performance.now()) {
  dom.svg.innerHTML = "";
  const edgesLayer = svgElement("g");
  const nodesLayer = svgElement("g");
  const materialsLayer = svgElement("g");
  dom.svg.append(edgesLayer, nodesLayer, materialsLayer);

  const renderedEdges = new Set();
  for (const node of state.nodes.values()) {
    for (const next of node.next) {
      const key = [node.code, next].sort((a, b) => a - b).join("-");
      if (renderedEdges.has(key)) continue;
      renderedEdges.add(key);
      const [x1, y1] = positions[node.code];
      const [x2, y2] = positions[next];
      const line = svgElement("line", { x1, y1, x2, y2, class: edgeClass(node.code, next, now) });
      edgesLayer.append(line);
    }
  }

  for (const node of state.nodes.values()) {
    const [x, y] = positions[node.code];
    const type = node.type.toLowerCase();
    nodesLayer.append(svgElement("circle", { cx: x, cy: y, r: node.type === "Normal" ? 8 : 12, class: `node ${type}` }));
    nodesLayer.append(svgElement("text", { x: x - 18, y: y - 18, class: "node-label" }, String(node.code)));
  }

  for (const material of state.materials.values()) {
    if (material.state === "Completed") continue;
    const { x, y, moving } = getMaterialDrawPosition(material, now);
    const taskShort = material.taskId.slice(-4);
    const group = svgElement("g", { transform: `translate(${x - 12}, ${y - 12})` });
    const cls = `material ${moving ? "moving" : ""} ${material.state.startsWith("Blocked") || material.state === "WaitingExitPickup" ? "waiting" : ""}`;
    group.append(svgElement("rect", { width: 24, height: 24, rx: 3, class: cls }));
    group.append(svgElement("text", { x: 12, y: 12, class: "material-label" }, taskShort));
    materialsLayer.append(group);
  }
}

function edgeClass(a, b, now = performance.now()) {
  for (const material of state.materials.values()) {
    const path = material.path || [];
    const currentIndex = path.indexOf(material.current);
    if (isMaterialAnimating(material, now) && connects(material.previous, material.current, a, b)) {
      return "edge occupied";
    }
    if (material.state.startsWith("Blocked")) {
      const next = path[currentIndex + 1];
      if (connects(material.current, next, a, b)) return "edge blocked";
    }
  }
  return "edge";
}

function connects(from, to, a, b) {
  return (from === a && to === b) || (from === b && to === a);
}

function isMaterialAnimating(material, now = performance.now()) {
  if (!material.moveStartedAt || !material.moveDurationMs) return false;
  if (!material.previous || material.previous === material.current) return false;
  return now - material.moveStartedAt < material.moveDurationMs;
}

function getMaterialDrawPosition(material, now = performance.now()) {
  const [toX, toY] = positions[material.current];
  if (!isMaterialAnimating(material, now)) {
    return { x: toX, y: toY, moving: false };
  }

  const [fromX, fromY] = positions[material.previous] || [toX, toY];
  const rawProgress = (now - material.moveStartedAt) / material.moveDurationMs;
  const progress = Math.min(Math.max(rawProgress, 0), 1);
  const eased = easeInOut(progress);
  return {
    x: fromX + (toX - fromX) * eased,
    y: fromY + (toY - fromY) * eased,
    moving: true
  };
}

function easeInOut(progress) {
  return progress < 0.5
    ? 2 * progress * progress
    : 1 - Math.pow(-2 * progress + 2, 2) / 2;
}

function startAnimationLoop() {
  if (state.animationFrame) return;

  const tick = () => {
    const now = performance.now();
    renderSvg(now);

    if ([...state.materials.values()].some(material => isMaterialAnimating(material, now))) {
      state.animationFrame = requestAnimationFrame(tick);
      return;
    }

    state.animationFrame = null;
    renderSvg(performance.now());
  };

  state.animationFrame = requestAnimationFrame(tick);
}

function renderTasks() {
  const tasks = [...state.tasks.values()].sort((a, b) => a.createdAt - b.createdAt);
  dom.taskList.innerHTML = "";
  if (!tasks.length) {
    dom.taskList.innerHTML = `<div class="empty">暂无任务</div>`;
    return;
  }

  for (const task of tasks) {
    const card = document.createElement("button");
    card.type = "button";
    card.className = `task-card ${task.id === state.selectedTaskId ? "selected" : ""}`;
    card.innerHTML = `
      <strong>${task.id}</strong>
      <span class="status ${statusClass(task.state)}">${task.state}</span>
      <div>入口：${task.entry || "-"} | 出口：${task.targetExit || "自动"}</div>
      <div>阻塞：${task.blockReason || "-"}</div>
    `;
    card.addEventListener("click", () => {
      state.selectedTaskId = task.id;
      render();
    });
    dom.taskList.append(card);
  }
}

function renderOccupancy() {
  dom.occupancyList.innerHTML = "";
  const rows = [...state.occupancy.entries()].sort((a, b) => a[0] - b[0]);
  if (!rows.length) {
    dom.occupancyList.innerHTML = `<div class="empty">暂无占用</div>`;
    return;
  }
  for (const [code, taskId] of rows) {
    const div = document.createElement("div");
    div.className = "compact-row";
    div.textContent = `${code} 被 ${taskId} 占用`;
    dom.occupancyList.append(div);
  }
}

function renderLogs() {
  dom.logList.innerHTML = "";
  for (const item of state.logs.slice(-80).reverse()) {
    const row = document.createElement("div");
    row.className = "log-row";
    row.textContent = item;
    dom.logList.append(row);
  }
}

function statusClass(stateName) {
  if (stateName === "Completed") return "completed";
  if (stateName === "Moving") return "moving";
  if (stateName === "WaitingExitPickup") return "waitingExit";
  if (stateName.includes("Blocked")) return "blocked";
  if (stateName === "Active") return "active";
  return "";
}

function svgElement(tag, attrs = {}, text = "") {
  const element = document.createElementNS(svgNS, tag);
  for (const [key, value] of Object.entries(attrs)) {
    element.setAttribute(key, value);
  }
  if (text) element.textContent = text;
  return element;
}

function log(message) {
  const time = new Date().toLocaleTimeString();
  state.logs.push(`${time} ${message}`);
}
