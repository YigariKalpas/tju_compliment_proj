"use strict";

const $ = (id) => document.getElementById(id);

const stageLabels = {
    lexer: "词法",
    syntax: "语法",
    sema: "语义",
    astGraph: "AST 图",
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

function setBanner(text, isError) {
    const banner = $("startup-banner");
    banner.textContent = text;
    banner.className = "banner " + (isError ? "banner-error" : "banner-info");
}

function showRunError(message) {
    const box = $("run-error");
    if (!message) {
        box.textContent = "";
        box.classList.add("hidden");
        return;
    }
    box.textContent = message;
    box.classList.remove("hidden");
}

function renderStages(stages, fallbackText) {
    const container = $("stages");
    container.replaceChildren();
    if (!stages) {
        const span = document.createElement("span");
        span.className = "muted";
        span.textContent = fallbackText || "尚未运行";
        container.append(span);
        return;
    }
    for (const [key, label] of Object.entries(stageLabels)) {
        const status = stages[key] || "skipped";
        const badge = document.createElement("span");
        badge.className = "stage-badge " + status;
        badge.dataset.stage = key;
        badge.dataset.status = status;
        badge.textContent = label + "：" + (statusLabels[status] || status);
        container.append(badge);
    }
}

function replaceSvg(box, svg, alt, urls) {
    box.replaceChildren();
    if (!svg) {
        box.textContent = "未生成 SVG（见诊断或下方 DOT）";
        return;
    }
    const blob = new Blob([svg], { type: "image/svg+xml;charset=utf-8" });
    const url = URL.createObjectURL(blob);
    urls.push(url);
    const img = document.createElement("img");
    img.alt = alt;
    img.src = url;
    box.append(img);
}

function setArtifact(id, value) {
    $(id).textContent = (value === null || value === undefined) ? "（未生成）" : value;
}

function renderRun(payload) {
    showRunError(payload.startup && payload.error ? payload.error : "");
    const artifacts = payload.artifacts || {};
    $("diagnostics").textContent = payload.stderr || "（无诊断）";
    $("stdout").textContent = payload.stdout || "（无执行输出）";
    $("input-echo").textContent = payload.input === "" ? "（空输入）" : (payload.input || "");
    setArtifact("tokens", artifacts.tokens);
    setArtifact("ast-text", artifacts.astText);
    setArtifact("ast-dot", artifacts.astDot);
    setArtifact("tac", artifacts.tac);
    $("stderr").textContent = payload.stderr || "（无 stderr）";
    revokeUrls(runObjectUrls);
    const svgBox = $("ast-svg-box");
    if (artifacts.astSvg) {
        replaceSvg(svgBox, artifacts.astSvg, "AST SVG", runObjectUrls);
    } else {
        svgBox.replaceChildren();
        svgBox.textContent = "未生成 AST SVG（见诊断或 DOT）";
    }
    renderStages(payload.stages, "未返回阶段状态");
}

function renderRunFailure(message) {
    showRunError(message);
    renderStages(null, "本次未运行");
    $("diagnostics").textContent = "（本次请求失败）";
    $("stdout").textContent = "（本次未运行）";
    $("input-echo").textContent = "（本次未运行）";
    $("tokens").textContent = "（本次未运行）";
    $("ast-text").textContent = "（本次未运行）";
    $("ast-dot").textContent = "（本次未运行）";
    $("tac").textContent = "（本次未运行）";
    $("stderr").textContent = "（本次未运行）";
    revokeUrls(runObjectUrls);
    $("ast-svg-box").replaceChildren();
    $("ast-svg-box").textContent = "本次未运行";
}

async function runFlow() {
    const button = $("run-button");
    button.disabled = true;
    $("run-status").textContent = "运行中…";
    try {
        const payload = await api("/api/run", {
            method: "POST",
            headers: { "Content-Type": "application/json" },
            body: JSON.stringify({
                source: $("source").value,
                input: $("input").value,
            }),
        });
        renderRun(payload);
        $("run-status").textContent =
            payload.exitCode === null || payload.exitCode === undefined
                ? "执行异常"
                : "退出码: " + payload.exitCode;
    } catch (error) {
        renderRunFailure(error.message);
        $("run-status").textContent = "运行失败";
    } finally {
        button.disabled = false;
    }
}

async function loadSamples() {
    const container = $("sample-buttons");
    try {
        const data = await api("/api/samples");
        container.replaceChildren();
        for (const sample of data.samples) {
            const button = document.createElement("button");
            button.type = "button";
            button.textContent = sample.label;
            button.dataset.sampleId = sample.id;
            button.addEventListener("click", () => {
                $("source").value = sample.source;
                $("input").value = sample.input;
                $("run-status").textContent = "已加载样例：" + sample.label;
                renderStages(null, "样例已加载，点击运行查看结果");
                showRunError("");
            });
            container.append(button);
        }
    } catch (error) {
        container.replaceChildren();
        const span = document.createElement("span");
        span.className = "muted";
        span.textContent = "加载样例失败：" + error.message;
        container.append(span);
    }
}

async function loadHealth() {
    try {
        const data = await api("/api/health");
        let message = "本地桥接服务已连接。mc: " + data.mc;
        if (data.dot) {
            message += "；dot: " + data.dot;
        } else {
            message += "；未找到 Graphviz dot，AST SVG 阶段会报错并保留 DOT。";
        }
        setBanner(message, !data.mcExists || !data.dot);
    } catch (error) {
        setBanner("启动错误：无法连接本地桥接服务。" + error.message, true);
    }
}

function renderGenerator(data) {
    const status = $("generator-status");
    const counts = $("generator-counts");
    const graphs = $("generator-graphs");
    revokeUrls(generatorObjectUrls);
    counts.replaceChildren();
    graphs.replaceChildren();
    if (data.startup && data.error) {
        status.textContent = data.error;
        $("lr-summary").textContent = "（未加载）";
        return;
    }
    status.textContent = "真实生成器产物已加载（退出码: " + String(data.exitCode) + "）";
    if (data.counts) {
        for (const [name, label] of [["nfa", "NFA"], ["dfa", "DFA"], ["min", "MIN"]]) {
            const chip = document.createElement("span");
            chip.className = "count-chip";
            chip.textContent = label + " = " + data.counts[name];
            counts.append(chip);
        }
    } else {
        const chip = document.createElement("span");
        chip.className = "count-chip";
        chip.textContent = "状态数：未解析到（见 stderr）";
        counts.append(chip);
    }
    for (const name of ["nfa", "dfa", "min"]) {
        const card = document.createElement("article");
        card.className = "graph-card";
        const heading = document.createElement("h3");
        heading.textContent = graphLabels[name] + " 自动机图";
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
    $("lr-summary").textContent = data.lrSummary || (data.lrError ? "LR 摘要不可用：" + data.lrError : "（无输出）");
    if (data.stderr) {
        status.textContent += "；stderr: " + data.stderr.trim();
    }
}

async function loadGenerator() {
    const status = $("generator-status");
    status.textContent = "加载中…";
    try {
        const data = await api("/api/generator");
        renderGenerator(data);
    } catch (error) {
        status.textContent = "加载生成器详情失败：" + error.message;
        $("generator-counts").replaceChildren();
        $("generator-graphs").replaceChildren();
        $("lr-summary").textContent = "（加载失败）";
    }
}

async function loadExperimentDetail(id) {
    const note = $("experiment-note");
    try {
        const data = await api("/api/experiments/" + encodeURIComponent(id));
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

function init() {
    $("run-button").addEventListener("click", runFlow);
    $("generator-refresh").addEventListener("click", loadGenerator);
    loadHealth();
    loadSamples();
    loadExperiments();
    loadGenerator();
}

document.addEventListener("DOMContentLoaded", init);
