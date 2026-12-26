"use strict";

const $ = (id) => document.getElementById(id);

const stageLabels = {
    lexer: "词法",
    syntax: "语法",
    astGraph: "AST 图",
    sema: "语义",
    tac: "TAC",
    run: "执行",
};

const statusLabels = {
    pass: "通过",
    error: "错误",
    skipped: "未执行",
};

const graphLabels = {
    nfa: "NFA",
    dfa: "DFA",
    min: "最小化 DFA",
};

const runObjectUrls = [];
const generatorObjectUrls = [];

function revokeUrls(urls) {
    while (urls.length > 0) {
        URL.revokeObjectURL(urls.pop());
    }
}

async function api(url, options) {
    const response = await fetch(url, options);
    const text = await response.text();
    let payload;
    try {
        payload = text ? JSON.parse(text) : {};
    } catch (error) {
        throw new Error("服务返回了非 JSON 响应：" + text.slice(0, 200));
    }
    if (!response.ok) {
        const error = new Error(payload.error || ("HTTP " + response.status));
        error.payload = payload;
        throw error;
    }
    return payload;
}

function selectPanel(button, key) {
    for (const item of button.parentElement.querySelectorAll("button")) {
        const active = item === button;
        item.setAttribute("aria-pressed", String(active));
        $(item.dataset[key]).hidden = !active;
    }
}

function renderStages(stages = {}) {
    const container = $("stages");
    container.replaceChildren();
    for (const [key, label] of Object.entries(stageLabels)) {
        const status = stages[key] || "pending";
        const badge = document.createElement("span");
        badge.className = "stage-badge " + status;
        badge.dataset.stage = key;
        badge.textContent = label;
        const state = document.createElement("small");
        state.textContent = statusLabels[status] || "待运行";
        badge.append(state);
        container.append(badge);
    }
}

function replaceSvg(box, svg, alt, urls) {
    const url = URL.createObjectURL(new Blob([svg], { type: "image/svg+xml;charset=utf-8" }));
    urls.push(url);
    const img = new Image();
    img.alt = alt;
    img.src = url;
    const viewport = document.createElement("div");
    viewport.className = "viewport";
    viewport.append(img);
    const tools = document.createElement("div");
    tools.className = "zoom";
    let scale = 1;
    function zoom(factor) {
        scale = factor ? Math.min(20, Math.max(1, scale * factor)) : 1;
        const x = (viewport.scrollLeft + viewport.clientWidth / 2) / viewport.scrollWidth;
        const y = (viewport.scrollTop + viewport.clientHeight / 2) / viewport.scrollHeight;
        img.style.width = img.style.height = (scale * 100) + "%";
        viewport.scrollLeft = x * viewport.scrollWidth - viewport.clientWidth / 2;
        viewport.scrollTop = y * viewport.scrollHeight - viewport.clientHeight / 2;
    }
    for (const [text, factor, label] of [["−", 0.67, "缩小"], ["适应", 0, "适应窗口"], ["+", 1.5, "放大"]]) {
        const control = document.createElement("button");
        control.textContent = text;
        control.title = label;
        control.setAttribute("aria-label", label + alt);
        control.onclick = () => zoom(factor);
        tools.append(control);
    }
    box.replaceChildren(viewport, tools);
}

const source = $("source");
const input = $("input");
let revision = 0;
let samples = [];

function syncScroll() {
    $("highlight").style.height = $("lines").style.height = source.clientHeight + "px";
    $("highlight").style.width = source.clientWidth + "px";
    $("highlight").scrollTop = $("lines").scrollTop = source.scrollTop;
    $("highlight").scrollLeft = source.scrollLeft;
}

// 只给编辑器着色。右侧 Token 始终取自 mc 的实际输出。
function highlight() {
    const lines = source.value.split("\n");
    $("lines").textContent = lines.map((_, i) => i + 1).join("\n");
    $("position").textContent = lines.length + " 行  ·  UTF-8";
    const fragment = document.createDocumentFragment();
    for (const part of source.value.split(/(\/\/[^\n]*|\/\*[\s\S]*?\*\/|\b(?:int|if|else|while|read|write|\d+)\b)/g)) {
        if (!part) continue;
        const span = document.createElement("span");
        if (/^(int|if|else|while)$/.test(part)) span.className = "keyword";
        else if (/^(read|write)$/.test(part)) span.className = "builtin";
        else if (/^\d+$/.test(part)) span.className = "number";
        else if (/^\/[/*]/.test(part)) span.className = "comment";
        span.textContent = part;
        fragment.append(span);
    }
    fragment.append("\n");
    $("highlight").replaceChildren(fragment);
    syncScroll();
}

function clearRun(message = "待运行") {
    revision++;
    revokeUrls(runObjectUrls);
    $("run-error").hidden = true;
    $("run-status").textContent = message;
    $("run-status").className = "";
    $("diagnostics").className = "";
    renderStages();
    for (const id of ["tokens", "ast-text", "ast-dot", "tac", "ast-svg-box", "input-echo", "stdout", "diagnostics"]) {
        $(id).textContent = "—";
    }
    $("ast-svg-box").textContent = message;
    $("original-tac").hidden = $("tac-summary").hidden = true;
    $("original-tac").textContent = $("tac-summary").textContent = "";
}

function renderRun(payload) {
    const artifacts = payload.artifacts;
    $("diagnostics").textContent = payload.stderr || "无诊断";
    $("diagnostics").className = payload.exitCode !== 0 ? "error" : payload.stderr ? "warning" : "";
    $("stdout").textContent = payload.stdout || "无输出";
    $("input-echo").textContent = payload.input || "空输入";
    for (const [id, value] of Object.entries({
        tokens: artifacts.tokens, "ast-text": artifacts.astText, "ast-dot": artifacts.astDot, tac: artifacts.tac,
    })) {
        $(id).textContent = value == null ? "未生成" : value || "无指令";
    }
    if (artifacts.originalTac != null && artifacts.tac != null) {
        const count = text => text.split("\n").filter(line => line.trim()).length;
        const before = count(artifacts.originalTac), after = count(artifacts.tac);
        $("original-tac").hidden = $("tac-summary").hidden = false;
        $("original-tac").textContent = artifacts.originalTac || "无指令";
        $("tac-summary").textContent = "原始 " + before + " 条 → 优化后 " + after +
            " 条（执行右侧代码）";
    }
    if (artifacts.astSvg) {
        replaceSvg($("ast-svg-box"), artifacts.astSvg, "AST SVG", runObjectUrls);
    } else {
        $("ast-svg-box").textContent = "未生成 AST 图，请查看运行诊断";
    }
    renderStages(payload.stages);
    $("run-status").className = payload.exitCode === 0 ? "pass" : "error";
    $("run-status").textContent = payload.timedOut ? "执行超时" : payload.outputLimited ? "输出过长" :
        "退出码 " + payload.exitCode;
    document.querySelector(".console").scrollTop = 0;
    if (payload.exitCode !== 0 && !$("workspace").hidden) $("diagnostics").scrollIntoView({ block: "nearest" });
}

async function runFlow() {
    const button = $("run-button");
    if (button.disabled) return;
    button.disabled = true;
    clearRun("运行中…");
    const current = revision;
    try {
        const payload = await api("/api/run", {
            method: "POST",
            headers: { "Content-Type": "application/json" },
            body: JSON.stringify({ source: source.value, input: input.value, optimize: $("optimize").checked }),
        });
        if (current === revision) renderRun(payload);
    } catch (error) {
        if (current !== revision) return;
        clearRun("运行失败");
        $("run-error").textContent = error.message;
        $("run-error").hidden = false;
    } finally {
        button.disabled = false;
    }
}

function resetSample() {
    const sample = samples[$("samples").selectedIndex];
    if (!sample) return;
    source.value = sample.source;
    input.value = sample.input;
    $("optimize").checked = sample.id === "normal-optimize";
    if ($("optimize").checked)
        selectPanel(document.querySelector('[data-product="tac-panel"]'), "product");
    $("filename").textContent = sample.id.startsWith("normal-") ? sample.id.slice(7) + ".mc" : "example.mc";
    source.scrollTop = source.scrollLeft = 0;
    highlight();
    clearRun();
}

async function loadWorkspace() {
    const banner = $("startup-banner");
    try {
        const [health, data] = await Promise.all([api("/api/health"), api("/api/samples")]);
        banner.title = [health.mc, health.dot].filter(Boolean).join("\n");
        banner.textContent = !health.mcExists ? "未找到 mc" : !health.dot ? "未找到 Graphviz" : "本地服务已连接";
        banner.className = health.mcExists && health.dot ? "pass" : "error";
        samples = data.samples;
        $("samples").replaceChildren(...samples.map(item => new Option(item.label, item.id)));
        $("run-button").disabled = false;
        resetSample();
        await runFlow();
    } catch (error) {
        banner.textContent = "服务连接失败";
        banner.className = "error";
        $("run-error").hidden = false;
        $("run-error").textContent = error.message;
    }
}

function renderGenerator(data) {
    const status = $("generator-status");
    const graphs = $("generator-graphs");
    revokeUrls(generatorObjectUrls);
    graphs.replaceChildren();
    if (data.startup && data.error) {
        status.textContent = data.error;
        $("lr-summary").textContent = "（未加载）";
        return;
    }
    status.textContent = data.exitCode === 0 ? "实时生成 · specs/mini-c.lex" : "生成失败 " + data.stderr;
    for (const name of ["nfa", "dfa", "min"]) {
        const card = document.createElement("article");
        card.className = "graph-card";
        const heading = document.createElement("h3");
        heading.textContent = graphLabels[name] + (data.counts ? "  ·  " + data.counts[name] + " 个状态" : "");
        card.append(heading);
        const svgBox = document.createElement("div");
        svgBox.className = "svg-box";
        const svg = data.svgs ? data.svgs[name] : null;
        if (svg) {
            replaceSvg(svgBox, svg, graphLabels[name] + " SVG", generatorObjectUrls);
        } else {
            svgBox.textContent = (data.svgErrors && data.svgErrors[name]) || "未生成 SVG，仅显示 DOT";
        }
        card.append(svgBox);
        const details = document.createElement("details");
        const summary = document.createElement("summary");
        summary.textContent = "查看 DOT 原文";
        const pre = document.createElement("pre");
        pre.className = "output-box";
        pre.textContent = (data.dots && data.dots[name]) || "（未生成）";
        details.append(summary, pre);
        card.append(details);
        graphs.append(card);
    }
    $("lr-summary").textContent = [data.lrError, data.lrSummary].filter(Boolean).join("\n") || "无输出";
}

async function loadGenerator() {
    const status = $("generator-status");
    status.textContent = "加载中…";
    $("generator-refresh").disabled = true;
    try {
        const data = await api("/api/generator");
        renderGenerator(data);
    } catch (error) {
        status.textContent = "加载生成器详情失败：" + error.message;
        $("generator-graphs").replaceChildren();
        $("lr-summary").textContent = "（加载失败）";
    } finally {
        $("generator-refresh").disabled = false;
    }
}

async function loadExperimentDetail(id) {
    const note = $("experiment-note");
    note.textContent = "读取中…";
    for (const box of document.querySelectorAll("#experiments pre")) box.textContent = "";
    try {
        const data = await api("/api/experiments/" + encodeURIComponent(id));
        if ($("experiment-select").value !== id) return;
        if (data.error) {
            note.textContent = data.error;
            return;
        }
        note.textContent = data.note || "仓库保存的真实产物";
        $("exp-rules").textContent = data.rules || "（无）";
        $("exp-input").textContent = data.input || "（无）";
        $("exp-output").textContent = data.output || "（无）";
        $("exp-explain").textContent = data.explain || "（无）";
    } catch (error) {
        if ($("experiment-select").value !== id) return;
        note.textContent = "加载实验失败：" + error.message;
    }
}

async function loadExperiments() {
    const select = $("experiment-select");
    try {
        const data = await api("/api/experiments");
        select.replaceChildren();
        if (!data.cases || data.cases.length === 0) {
            $("experiment-note").textContent = "未找到已保存的规则实验";
            return;
        }
        for (const item of data.cases) {
            const option = document.createElement("option");
            option.value = item.id;
            option.textContent = item.label;
            select.append(option);
        }
        select.addEventListener("change", () => loadExperimentDetail(select.value));
        await loadExperimentDetail(select.value);
    } catch (error) {
        $("experiment-note").textContent = "加载实验列表失败：" + error.message;
    }
}

for (const button of document.querySelectorAll("[data-view]")) {
    button.onclick = () => {
        selectPanel(button, "view");
        if (button.dataset.view === "generator" && !$("generator-status").textContent) loadGenerator();
        if (button.dataset.view === "experiments" && !$("experiment-select").options.length) loadExperiments();
    };
}
for (const button of document.querySelectorAll("[data-product]")) {
    button.onclick = () => selectPanel(button, "product");
}
new ResizeObserver(syncScroll).observe(source);
source.onscroll = syncScroll;
source.oninput = () => { highlight(); clearRun(); };
input.oninput = () => clearRun();
$("optimize").onchange = () => clearRun();
$("samples").onchange = resetSample;
$("restore").onclick = resetSample;
$("run-button").onclick = runFlow;
$("generator-refresh").onclick = loadGenerator;
document.addEventListener("keydown", event => {
    if (!$("workspace").hidden && (event.ctrlKey || event.metaKey) && event.key === "Enter") {
        event.preventDefault();
        runFlow();
    }
});
loadWorkspace();
