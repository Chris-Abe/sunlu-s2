#pragma once

#include <Arduino.h>

const char kControlPage[] PROGMEM = R"HTML(
<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<meta id="themeColor" name="theme-color" content="#080d0f">
<link rel="icon" type="image/svg+xml" href="data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'%3E%3Crect width='24' height='24' rx='5' fill='%23080d0f'/%3E%3Cpath fill='%23c6f43d' d='M12 2C6.5 2 2 6.5 2 12h3c0-3.9 3.1-7 7-7s7 3.1 7 7h3C22 6.5 17.5 2 12 2M2 13h3c0 3.9 3.1 7 7 7s7-3.1 7-7h3c0 5.5-4.5 10-10 10S2 18.5 2 13m7 0h6v3H9v-3Z'/%3E%3C/svg%3E">
<title>SUNLU S2</title>
<script>(()=>{const p=localStorage.getItem('sunlu-s2-theme')||'auto',dark=p==='dark'||(p==='auto'&&matchMedia('(prefers-color-scheme:dark)').matches);document.documentElement.dataset.theme=dark?'dark':'light';document.documentElement.dataset.themePreference=p})()</script>
<style>
:root{
  color-scheme:dark;
  --bg:#080d0f;--surface:#0d1417;--surface-2:#111a1e;--line:#2a373c;
  --line-soft:#1c282d;--text:#eef1ed;--muted:#8e999b;--dim:#647073;
  --lime:#c6f43d;--violet:#bc85ff;--healthy:#91d83e;--danger:#ff6f6f;
  --input:#091013;--tooltip:#10171af0;--tooltip-border:#46545a;--shadow:#0008;
  --accent-ink:#101506;--selected:#0d1518;--selected-line:#8cae32;
  --hover-line:#536268;--danger-line:#62393c;--danger-surface:#2b1518;
  --target:#949d9f;--crosshair:#aeb7b8;--chart-bg:#0d1417;
  --radius:8px;--sans:Inter,ui-sans-serif,-apple-system,BlinkMacSystemFont,"Segoe UI",sans-serif;
  --mono:"SFMono-Regular",Consolas,"Liberation Mono",monospace
}
:root[data-theme="light"]{
  color-scheme:light;
  --bg:#f2f4f0;--surface:#ffffff;--surface-2:#e9eeea;--line:#c7d0ca;
  --line-soft:#dde3df;--text:#18211e;--muted:#5b6863;--dim:#727e79;
  --lime:#6f9200;--violet:#7542ad;--healthy:#588417;--danger:#b53d42;
  --input:#fbfcfa;--tooltip:#fffffff5;--tooltip-border:#aeb9b3;--shadow:#26332b24;
  --accent-ink:#f8ffeb;--selected:#f5faec;--selected-line:#789b16;
  --hover-line:#87938d;--danger-line:#c99a9c;--danger-surface:#fff0f0;
  --target:#68736f;--crosshair:#66736e;--chart-bg:#ffffff
}
*{box-sizing:border-box}
html{background:var(--bg)}
body{margin:0;background:var(--bg);color:var(--text);font:14px/1.45 var(--sans);-webkit-font-smoothing:antialiased}
button,input,select{font:inherit}
button{cursor:pointer}
.shell{width:min(1480px,100%);margin:0 auto;padding:0 22px 30px}
.topbar{height:68px;display:flex;align-items:center;justify-content:space-between;border-bottom:1px solid var(--line);gap:24px}
.run-bar{position:sticky;top:0;z-index:5;display:flex;align-items:center;justify-content:space-between;gap:8px 14px;min-height:44px;padding:7px 0;background:var(--bg);border-bottom:1px solid var(--line)}
.run-state{display:flex;align-items:center;gap:6px 12px;flex-wrap:wrap;min-width:0}.run-state strong{font-size:13px}.run-state .feedback{margin:0;min-height:0;flex-wrap:wrap;gap:6px 12px}.run-bar .btn{flex-shrink:0}
.brand{display:flex;align-items:center;gap:13px;min-width:0}
.brand-mark{width:4px;height:32px;border-radius:2px;background:var(--lime)}
.brand h1{margin:0;font-size:23px;font-weight:640;letter-spacing:.015em}
.brand-copy{color:var(--muted);font-size:12px;white-space:nowrap}
.top-actions,.connection{display:flex;align-items:center;gap:18px}.connection{color:var(--muted);font-size:12px}
.theme-picker{display:flex;border:1px solid var(--line);border-radius:5px;overflow:hidden}
.theme-picker button{border:0;border-left:1px solid var(--line);background:transparent;color:var(--muted);padding:5px 8px;font-size:11px}.theme-picker button:first-child{border-left:0}.theme-picker button.active{background:var(--surface-2);color:var(--text)}
.status{display:inline-flex;align-items:center;gap:7px;white-space:nowrap}
.status::before{content:"";width:7px;height:7px;border-radius:50%;background:var(--dim)}
.status.ok{color:var(--text)}.status.ok::before{background:var(--healthy)}
.status.bad{color:var(--danger)}.status.bad::before{background:var(--danger)}
.telemetry{display:grid;grid-template-columns:1.15fr repeat(4,1fr);border:1px solid var(--line);border-radius:var(--radius);margin:18px 0 12px;overflow:hidden}
.metric{min-width:0;padding:17px 20px 16px;border-left:1px solid var(--line)}
.metric:first-child{border-left:0}
.metric-label{color:var(--muted);font-size:12px;margin-bottom:7px}
.metric-value{font:500 30px/1 var(--mono);letter-spacing:-.045em;white-space:nowrap}
.metric.primary .metric-value{font-size:36px}
.metric-unit{font:500 13px/1 var(--sans);color:var(--muted);letter-spacing:0;margin-left:4px}
.metric-note{color:var(--dim);font-size:11px;margin-top:8px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.metric.heat .metric-value{color:var(--lime)}
.metric.humidity .metric-value{color:var(--violet)}
.air-insights{display:grid;grid-template-columns:repeat(5,1fr);margin:-1px 0 12px;border:1px solid var(--line);border-radius:var(--radius);overflow:hidden;background:var(--surface)}
.air-insight{min-width:0;padding:10px 14px;border-left:1px solid var(--line)}.air-insight:first-child{border-left:0}
.air-insight-label{color:var(--muted);font-size:10px}.air-insight-value{margin-top:3px;font:500 13px var(--mono);white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.session-insights{padding:14px 18px;border-top:1px solid var(--line)}
.session-insights>summary{cursor:pointer;font-size:12px;font-weight:600}.session-insights[open]>summary{margin-bottom:10px}
.insight-scroll{overflow-x:auto}.insight-scroll-hint{display:none}@media(max-width:560px){.session-insights{padding:14px}.insight-table th:first-child{min-width:118px;max-width:118px;white-space:normal;position:sticky;left:0;background:var(--surface)}.insight-table th,.insight-table td{padding:8px 6px}.insight-scroll-hint{display:block;margin:8px 0 0;font-size:10px;color:var(--muted)}}.insight-table{width:100%;border-collapse:collapse;font-size:12px}.insight-table th,.insight-table td{padding:8px 10px;text-align:right;border-bottom:1px solid var(--line-soft);white-space:nowrap}.insight-table th:first-child,.insight-table td:first-child{text-align:left}.insight-table td{font-family:var(--mono)}.insight-table th{color:var(--muted);font-weight:500}.insight-caption{margin:0 0 8px;color:var(--muted);font-size:11px;line-height:1.5}
.graph-panel{border:1px solid var(--line);border-radius:var(--radius);background:var(--surface);overflow:hidden}
.graph-head{display:flex;align-items:center;justify-content:space-between;gap:16px;padding:15px 18px 13px;border-bottom:1px solid var(--line-soft)}
.graph-head h2,.section-head h2{font-size:16px;font-weight:570;margin:0}
.graph-tools{display:flex;align-items:center;justify-content:flex-end;gap:18px;flex-wrap:wrap}
.tool-group{display:flex;align-items:center;gap:8px}
.tool-label{color:var(--muted);font-size:12px}
.segments{display:flex;border:1px solid var(--line);border-radius:5px;overflow:hidden}
.segments button{min-width:54px;border:0;border-left:1px solid var(--line);border-radius:0;background:transparent;color:var(--muted);padding:6px 10px;font-size:12px}
.segments button:first-child{border-left:0}
.segments button:hover{color:var(--text);background:var(--surface-2)}
.segments button.active{color:var(--accent-ink);background:var(--lime)}
.chart-wrap{position:relative;height:430px;min-height:300px}
#chart{display:block;width:100%;height:100%;touch-action:pan-y}
.chart-tooltip{position:absolute;z-index:3;min-width:178px;padding:10px 11px;border:1px solid var(--tooltip-border);border-radius:6px;background:var(--tooltip);box-shadow:0 10px 30px var(--shadow);pointer-events:none;opacity:0;transform:translate(10px,-50%);transition:opacity .08s;color:var(--text);font-size:12px}
.chart-tooltip.visible{opacity:1}
.tip-time{font:500 12px var(--mono);padding-bottom:7px;margin-bottom:6px;border-bottom:1px solid var(--line)}
.tip-row{display:flex;justify-content:space-between;gap:18px;margin-top:4px;color:var(--muted)}
.tip-row strong{color:var(--text);font:500 12px var(--mono)}
.tip-dot{display:inline-block;width:7px;height:7px;border-radius:50%;margin-right:7px}
.legend{display:flex;align-items:center;gap:24px;flex-wrap:wrap;padding:10px 18px 14px;border-top:1px solid var(--line-soft)}
.legend button{display:flex;align-items:center;gap:9px;border:0;background:none;color:var(--muted);padding:3px 0;font-size:12px}
.legend button.off{opacity:.38}
.swatch{width:26px;height:2px;background:var(--text)}
.swatch.target{height:0;border-top:2px dashed var(--target);background:none}
.swatch.heater{background:var(--lime)}.swatch.rh{background:var(--violet)}
.legend-value{font-family:var(--mono);color:var(--text)}
.session-controls{display:grid;grid-template-columns:minmax(190px,1fr) minmax(190px,1fr) auto minmax(180px,auto);align-items:end;gap:10px 14px;padding:12px 18px;border-top:1px solid var(--line-soft)}
.session-controls .field label{margin-bottom:4px}.session-controls select{min-height:32px;padding:5px 9px;font-size:12px}.session-controls .btn{min-height:32px;padding:5px 11px}
.comparison-note{align-self:center;color:var(--muted);font-size:11px}.comparison-note.active{color:var(--violet)}
.content-grid{display:grid;grid-template-columns:1.15fr .85fr;margin-top:12px;border:1px solid var(--line);border-radius:var(--radius);overflow:hidden;background:var(--surface)}
.section{min-width:0;padding:18px;border-top:1px solid var(--line);border-left:1px solid var(--line)}
.programs-section{grid-column:1/-1;border-top:0;border-left:0;padding:0}
.pi-section{border-left:0}
.mqtt-section{grid-column:1/-1;border-left:0}
.section-head{display:flex;align-items:center;justify-content:space-between;gap:14px;margin-bottom:15px}
.section-kicker{color:var(--muted);font-size:11px}
.form-grid{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:12px}
.form-grid.two{grid-template-columns:repeat(2,minmax(0,1fr))}
.field{min-width:0}
.check-option{display:flex;align-items:center;gap:8px;min-height:37px;margin:0;color:var(--muted);font-size:11px}
.check-option input{width:16px;min-height:16px;padding:0;accent-color:var(--lime)}
label{display:block;color:var(--muted);font-size:11px;margin-bottom:5px}
input,select{width:100%;min-height:37px;border:1px solid var(--line);border-radius:5px;background:var(--input);color:var(--text);padding:8px 10px;outline:none}
input:focus,select:focus{border-color:var(--lime);box-shadow:0 0 0 1px var(--lime)}
.button-row{display:flex;gap:9px;flex-wrap:wrap;margin-top:13px}
.btn{width:auto;min-height:36px;border:1px solid var(--line);border-radius:5px;background:transparent;color:var(--text);padding:8px 14px;font-weight:540}
.btn:hover{border-color:var(--hover-line);background:var(--surface-2)}
.btn.primary{border-color:var(--lime);color:var(--lime)}
.btn.primary:hover{background:var(--lime);color:var(--accent-ink)}
.btn.danger{border-color:var(--danger-line);color:var(--danger)}
.btn.danger:hover{border-color:var(--danger);background:var(--danger-surface)}
.btn:disabled{cursor:not-allowed;opacity:.42;background:transparent!important;color:var(--muted)!important;border-color:var(--line)!important}
.btn.fill{flex:1}.btn.block{width:100%}
.quick{display:flex;gap:7px;flex-wrap:wrap;margin-top:12px}
.quick .btn{padding:6px 10px;min-height:30px;color:var(--muted);font-size:12px}
.programs-section .section-head{padding:18px 18px 0;margin-bottom:13px}
.program-table{border-top:1px solid var(--line-soft)}
.program-head,.program-row{display:grid;grid-template-columns:minmax(150px,1fr) repeat(3,minmax(90px,.75fr)) minmax(72px,.45fr) minmax(150px,.8fr);align-items:center;column-gap:16px}
.program-head{min-height:38px;padding:0 18px;color:var(--muted);font-size:11px;border-bottom:1px solid var(--line-soft)}
.program-item{position:relative;border-bottom:1px solid var(--line-soft)}
.program-item.selected{margin:-1px 4px 0;border:1px solid var(--selected-line);border-radius:4px;background:var(--selected)}
.program-row{min-height:50px;padding:0 14px}
.program-identity,.program-values{display:contents}
.program-item:not(.selected) .program-row:hover{background:var(--surface-2)}
.program-name{border:0;background:none;color:var(--text);padding:12px 0;text-align:left;font-weight:620}
.program-value{color:var(--text);font-family:var(--mono);font-variant-numeric:tabular-nums}
.program-led{font-family:var(--sans)}
.program-action{justify-self:start;min-width:66px}
.program-item.selected .program-name{color:var(--lime)}
.program-editing{justify-self:start;color:var(--lime);font-size:11px;font-weight:600}
.program-row-actions{display:flex;align-items:center;gap:7px;justify-self:start}
.program-row-actions .btn{min-width:62px;padding-left:11px;padding-right:11px}
.program-schedule-choice{display:flex;align-items:center;gap:7px;color:var(--muted);font-size:11px}
.program-schedule-label{display:none}
.program-schedule-choice input{width:16px;min-height:16px;padding:0;accent-color:var(--lime)}
.field-help{display:block;color:var(--muted);font-size:11px;margin-top:3px}
.program-editor{display:grid;grid-template-columns:repeat(4,minmax(110px,1fr));align-items:end;gap:12px 14px;padding:14px;border-top:1px solid var(--line-soft)}
.program-editor-actions{grid-column:1/-1;display:flex;align-items:center;justify-content:flex-end;gap:9px;flex-wrap:nowrap}
.program-editor-note{grid-column:1/-1;color:var(--muted);font-size:11px;margin-top:-3px;line-height:1.45}
.dirty-state{display:inline-flex;align-items:center;gap:7px;margin-right:auto;color:var(--lime);font-size:11px}
.dirty-state::before{content:"";width:6px;height:6px;border-radius:50%;background:var(--lime)}
.program-schedule{display:grid;grid-template-columns:1fr minmax(240px,310px) max-content max-content;align-items:end;gap:10px;padding:14px 18px}
.program-schedule .subsection-title{margin:0 18px 9px 0;align-self:center}
.program-schedule .field label{margin-bottom:5px}
.data-line{margin-top:12px;padding-top:11px;border-top:1px solid var(--line-soft);color:var(--muted);font-size:12px}
.data-line strong{color:var(--text);font-family:var(--mono);font-weight:500}
.proposal-grid{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:1px;margin-top:12px;border:1px solid var(--line-soft);background:var(--line-soft)}
.proposal-item{min-width:0;padding:9px 10px;background:var(--surface)}
.proposal-label{color:var(--dim);font-size:10px}.proposal-value{margin-top:2px;color:var(--text);font:500 12px var(--mono)}
.help{color:var(--dim);font-size:11px;margin:10px 0 0;max-width:68ch}
.subsection{padding-top:14px;margin-top:15px;border-top:1px solid var(--line-soft)}
.subsection-title{font-size:12px;font-weight:600;margin:0 0 10px}
.led-editor-section{grid-column:1/-1;border-left:0}
.led-editor{display:grid;grid-template-columns:230px minmax(0,1fr);gap:20px;align-items:center}
.led-ring{position:relative;width:210px;height:210px;margin:auto;border:1px solid var(--line);border-radius:50%;background:var(--input)}
.led-ring::after{content:"SUNLU S2";position:absolute;inset:63px;border:1px solid var(--line-soft);border-radius:50%;display:grid;place-items:center;color:var(--dim);font:10px var(--mono);pointer-events:none}
.led-segment{--angle:0deg;position:absolute;left:50%;top:50%;width:25px;height:25px;min-height:0;padding:0;border:1px solid var(--line);border-radius:50%;background:var(--surface-2);transform:translate(-50%,-50%) rotate(var(--angle)) translateY(-84px);box-shadow:0 0 0 3px var(--surface)}
.led-segment:hover{border-color:var(--lime)}.led-segment.on{border-color:var(--lime);background:var(--lime);box-shadow:0 0 0 3px var(--surface),0 0 12px color-mix(in srgb,var(--lime) 55%,transparent)}
.led-editor-controls{min-width:0}.led-frame-title{display:flex;align-items:baseline;justify-content:space-between;gap:10px;margin-bottom:10px}.led-frame-title strong{font:500 13px var(--mono)}
.led-frame-strip{display:flex;gap:6px;overflow-x:auto;padding:2px 0 7px;margin-bottom:10px}
.frame-chip{flex:0 0 auto;min-width:66px;min-height:34px;padding:5px 8px;border:1px solid var(--line);border-radius:5px;background:transparent;color:var(--muted);font:10px var(--mono)}.frame-chip.active{border-color:var(--lime);color:var(--text);background:var(--surface-2)}
.led-edit-actions{display:flex;gap:7px;flex-wrap:wrap}.led-edit-actions .btn{min-height:31px;padding:6px 10px;font-size:12px}
.led-save-row{display:flex;align-items:end;gap:10px;margin-top:13px}.led-save-row .field{width:180px}.led-dirty{color:var(--lime);font-size:11px;margin-left:auto}
.tabbar{display:flex;gap:4px;margin:-3px 0 13px}
.tabbar button{border:0;border-bottom:2px solid transparent;background:none;color:var(--muted);padding:7px 10px}
.tabbar button.active{color:var(--text);border-color:var(--lime)}
.diagnostics{grid-column:1/-1;min-width:0;border-top:1px solid var(--line);padding:18px}
.diagnostic-grid{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));border-top:1px solid var(--line-soft);border-left:1px solid var(--line-soft)}
.diagnostic-item{padding:10px 12px;border-right:1px solid var(--line-soft);border-bottom:1px solid var(--line-soft)}
.diagnostic-label{color:var(--muted);font-size:11px}.diagnostic-value{font:500 13px var(--mono);margin-top:3px;overflow-wrap:anywhere}
.diagnostic-value.warning{color:var(--danger)}
.table-wrap{overflow-x:auto}
table{width:100%;border-collapse:collapse;min-width:620px}
th,td{text-align:left;padding:10px;border-bottom:1px solid var(--line-soft);font-variant-numeric:tabular-nums}
th{color:var(--muted);font-size:11px;font-weight:500}
code{color:var(--muted);word-break:break-all;font:11px var(--mono)}
.hidden{display:none!important}
.sr-only{position:absolute!important;width:1px;height:1px;padding:0;margin:-1px;overflow:hidden;clip:rect(0,0,0,0);white-space:nowrap;border:0}
.feedback{display:flex;gap:14px;min-height:22px;margin-top:12px;font-size:12px}.notice{color:var(--lime)}.error{color:var(--danger)}
@media(max-width:980px){
  .telemetry{grid-template-columns:repeat(2,1fr)}.metric{border-top:1px solid var(--line)}.metric:first-child,.metric:nth-child(2){border-top:0}.metric:nth-child(odd){border-left:0}.metric:last-child{grid-column:1/-1}
  .content-grid{grid-template-columns:1fr}.section{border-left:0!important;border-top:1px solid var(--line)}.programs-section{border-top:0}
  .diagnostic-grid{grid-template-columns:repeat(2,1fr)}
  .program-editor{grid-template-columns:repeat(4,minmax(100px,1fr))}.program-editor-actions{grid-column:1/-1}
}
@media(max-width:820px){
  .program-head{display:none}.program-row{grid-template-columns:minmax(0,1fr) auto auto;column-gap:10px;padding:8px 10px}.program-identity{display:block;min-width:0}.program-name{display:block;padding:0;overflow-wrap:anywhere}.program-values{display:flex;gap:2px 8px;flex-wrap:wrap}.program-value{font-size:12px}.program-led{display:none}.program-schedule-choice{flex-direction:column;gap:2px;margin:0}.program-schedule-label{display:block}.program-row-actions{justify-self:end}
}
@media(max-width:680px){
  .shell{padding:0 12px 20px}.topbar{height:auto;padding:14px 0}.brand-copy{display:none}.top-actions{gap:9px}.connection{gap:4px 10px;flex-wrap:wrap;justify-content:flex-end}.theme-picker{flex-shrink:0}.theme-picker button{padding:5px 6px}
  .telemetry{grid-template-columns:1fr 1fr}.metric{padding:14px}.metric-value,.metric.primary .metric-value{font-size:27px}.metric.primary{grid-column:1/-1;border-left:0}.metric:last-child{grid-column:auto}.metric:nth-child(2){border-top:1px solid var(--line)}.metric:nth-child(even){border-left:0}.metric:nth-child(2n+3){border-left:1px solid var(--line)}
  .graph-head{align-items:flex-start;flex-direction:column}.graph-tools{justify-content:flex-start;gap:10px}.tool-group{align-items:flex-start;flex-direction:column}.chart-wrap{height:340px}
  .legend{gap:12px 18px}.form-grid,.form-grid.two{grid-template-columns:1fr 1fr}.diagnostic-grid{grid-template-columns:1fr}
  .program-action{min-width:58px;padding:6px 9px}.program-editor{grid-template-columns:1fr 1fr}.program-schedule{grid-template-columns:1fr auto auto}.program-schedule .subsection-title{grid-column:1/-1;margin:0}.program-schedule .field{grid-column:1/-1}
  .air-insights{grid-template-columns:1fr 1fr}.air-insight:nth-child(odd){border-left:0}.air-insight:nth-child(n+3){border-top:1px solid var(--line)}.air-insight:last-child{grid-column:1/-1}
  .session-controls{grid-template-columns:1fr 1fr}.session-controls .btn{width:100%}.comparison-note{grid-column:1/-1}
  .led-editor{grid-template-columns:1fr}.led-ring{width:200px;height:200px}.led-segment{transform:translate(-50%,-50%) rotate(var(--angle)) translateY(-79px)}
}
@media(max-width:420px){.form-grid,.form-grid.two,.program-editor,.session-controls{grid-template-columns:1fr}.topbar{flex-wrap:wrap;gap:10px}.top-actions{width:100%;justify-content:space-between}.segments button{min-width:46px;padding:6px}.metric-note{display:none}.program-row-actions .btn{min-width:54px;padding:6px 8px}.program-editor-actions{display:grid;grid-template-columns:1fr 1fr;width:100%}.program-editor-actions .btn{width:100%}.dirty-state{grid-column:1/-1;width:100%;margin-bottom:4px}.program-schedule{grid-template-columns:1fr 1fr}.program-schedule .btn{width:100%}.led-save-row{align-items:stretch;flex-direction:column}.led-save-row .field{width:100%}.led-dirty{margin-left:0}}
@media(max-width:420px){.metric.primary .metric-note,.metric.heat .metric-note{display:block}}
@media(prefers-reduced-motion:reduce){*{scroll-behavior:auto!important}.chart-tooltip{transition:none}}
.session-strip,.guide{margin:0 0 12px;border:1px solid var(--line);border-radius:var(--radius);background:var(--surface);padding:14px 18px}
.strip-row,.guide-nav{display:flex;align-items:center;justify-content:space-between;gap:10px;flex-wrap:wrap}
.strip-row strong,.guide strong{font-size:14px}
.strip-row small,.guide p,.timer-choice,.smart-cell span{color:var(--muted);font-size:12px;line-height:1.55}
.strip-row small,.smart-cell span{display:block}
.quick-add{display:flex;gap:6px;flex-wrap:wrap}
.quick-add .btn{min-height:36px;padding:7px 12px}
.smart-grid{display:grid;grid-template-columns:repeat(4,1fr);gap:14px;margin-top:14px;padding-top:14px;border-top:1px solid var(--line)}
.smart-cell b{display:block;font:500 13px var(--mono);margin:4px 0}
.smart-cell progress{display:block;width:100%;height:6px;accent-color:var(--lime)}
.timer-choice{display:block;margin:10px 0 16px}
.timer-choice input,.guide input[type=checkbox]{width:auto;min-height:0;vertical-align:middle;accent-color:var(--lime)}
.guide{border-left:3px solid var(--lime)}
.guide-nav{margin-top:12px;justify-content:flex-start}
.guide label{font-size:13px}
.guide select{width:auto;margin:6px}
.guide p{max-width:76ch;margin:6px 0}
.guide .section-kicker{display:block;margin-bottom:6px}
:root[data-accent=ocean]{--lime:#61dafa;--selected-line:#3993ad}
:root[data-accent=amber]{--lime:#ffc25b;--selected-line:#cc9031}
:root[data-theme=light][data-accent=ocean]{--lime:#006780;--selected:#eefaff}
:root[data-theme=light][data-accent=amber]{--lime:#925100;--selected:#fff7e9}
@media(max-width:720px){.smart-grid{grid-template-columns:1fr 1fr}.session-strip,.guide{padding:12px}.quick-add{width:100%}.quick-add .btn{flex:1}.guide select{max-width:100%}}
.monitor-controls,.timeline-tools,.choice-row{display:flex;align-items:center;gap:8px;flex-wrap:wrap}
.monitor-controls{justify-content:flex-end;margin:10px 0}
.monitor-controls select,.timeline-tools select{width:auto;min-width:0;max-width:100%}
#saveHealth{margin-right:auto;font-size:12px}body.monitor .monitor-controls button:last-child{display:none}
#pauseRun{margin-left:auto}
#recoveryBox,#staleBox{border-left-color:var(--danger)}
#staleBox{color:var(--danger);font-size:13px;margin:6px 0}
body.stale .telemetry,body.stale .air-insights,body.stale .session-strip{opacity:.55}
body.stale #quickAdd,body.stale #pauseRun{pointer-events:none;opacity:.5}
#preferences{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(215px,100%),1fr));gap:12px;padding:14px 0}
#preferences label{display:flex;gap:6px;flex-direction:column;min-width:0}
#preferences select,#preferences input{width:100%;margin:0;min-width:0}
#preferences input[type=color]{height:38px;padding:4px}
.choice-row{margin:8px 0}
.choice-row label{display:flex;align-items:center;gap:4px}
#panelOrder{display:flex;gap:6px;flex-wrap:wrap;margin:8px 0}
#panelOrder button{font-size:12px}
.timeline-tools{border-top:1px solid var(--line);padding:10px 16px;font-size:12px;color:var(--muted)}
.timeline-tools input{max-width:180px;width:40%;accent-color:var(--lime)}
#marks{display:flex;gap:8px;overflow-x:auto;padding:0 16px 10px}
#marks:empty{padding:0}
#marks button{font-size:12px;white-space:nowrap;min-height:36px}
#marks time{color:var(--lime);font-family:var(--mono)}
#life{margin-top:12px;padding:16px;border:1px solid var(--line);border-radius:var(--radius);background:var(--surface)}
#life summary{cursor:pointer;font-size:14px;font-weight:600}
#lifeGrid,.advanced-grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(145px,1fr));gap:15px;margin-top:12px}
#lifeGrid div,.advanced-grid div{color:var(--muted);font-size:12px}
#lifeGrid b,.advanced-grid b{display:block;color:var(--text);font:500 17px var(--mono);margin-top:6px;overflow-wrap:anywhere}
#advancedPanel{margin:12px 0}
#piPlot{display:block;width:100%;height:100px;margin-top:14px}
body:not([data-layout=advanced]) #advancedPanel{display:none}
body[data-layout=compact] .chart-wrap{height:240px;min-height:200px}
body[data-layout=compact] .metric.primary .metric-value,body[data-layout=compact] #remaining{font-size:clamp(28px,5vw,58px)}
body[data-layout=compact] .telemetry{grid-template-columns:repeat(2,minmax(0,1fr))}
body[data-layout=compact] .metric:not(.primary):not(:nth-child(4)),body[data-layout=compact] .air-insights,body[data-layout=compact] .session-controls,body[data-layout=compact] .session-insights{display:none}
body[data-layout=compact] .metric.primary{grid-column:auto}
body.monitor .content-grid,body.monitor #life,body.monitor #guide{display:none}
body.monitor .shell{width:100%}
body.monitor .chart-wrap{height:48vh}
body.monitor{background:var(--bg);overflow:auto}
main>.graph-panel,main>.telemetry,main>.air-insights{margin:12px 0}
.telemetry{grid-template-columns:repeat(auto-fit,minmax(min(180px,100%),1fr))}
@media(max-width:720px){.monitor-controls{justify-content:flex-start}.monitor-controls .btn,.monitor-controls select{font-size:12px;min-height:38px;padding:7px}.run-bar{flex-wrap:wrap}.run-state{min-width:120px;flex:1}.telemetry{grid-template-columns:repeat(2,minmax(0,1fr))}.metric.primary{grid-column:1/-1}.metric{padding:12px 9px}.metric-value{font-size:clamp(19px,5.6vw,27px)}body[data-layout=compact] #remaining{font-size:clamp(19px,5.5vw,30px)}.timeline-tools input{width:100%}.timeline-tools{padding:10px}}
</style>
</head>
<body>
<div class="shell">
  <header class="topbar">
    <div class="brand"><span class="brand-mark"></span><h1 id="dryerTitle">SUNLU S2</h1><span class="brand-copy">Filament dryer controller</span></div>
    <div class="top-actions"><div class="theme-picker" aria-label="Appearance"><button data-theme-choice="auto" onclick="setTheme('auto')">Auto</button><button data-theme-choice="light" onclick="setTheme('light')">Light</button><button data-theme-choice="dark" onclick="setTheme('dark')">Dark</button></div><div class="connection"><span id="stream" class="status">Live stream…</span><span id="link" class="status">SN8 connecting…</span></div></div>
  </header>

  <main>
    <div class="run-bar">
      <div class="run-state">
        <strong id="runState">Connecting to dryer</strong>
        <div class="feedback"><span id="notice" class="notice" role="status"></span><span id="error" class="error" role="alert"></span></div>
      </div>
      <button class="btn hidden" id="pauseRun">Pause</button>
      <button id="quickStop" class="btn danger hidden" onclick="cmd('stop')">Stop</button>
    </div>
    <div id="staleBox" class="hidden" role="alert"></div>
    <div class="monitor-controls">
      <span class="error" id="saveHealth"></span>
      <select aria-label="Layout" id="layout"><option value="standard">Standard</option><option value="compact">Compact</option><option value="advanced">Advanced</option></select>
      <button class="btn" id="monitor">Fullscreen</button>
      <button class="btn" onclick="showGuide(1,true)">Customize</button>
    </div>
    <section id="recoveryBox" class="guide hidden">
      <strong>Interrupted drying session</strong>
      <p id="recoveryInfo"></p>
      <p>Check the spool and dryer before restarting. The timer estimate may differ by five minutes. Recovery starts a new graph.</p>
      <div class="choice-row"><button class="btn primary" id="recoverRun">Resume drying</button><button class="btn" id="discardRun">Discard</button></div>
    </section>
    <section class="telemetry" aria-label="Live dryer status">
      <div class="metric primary"><div class="metric-label">Current temperature</div><div class="metric-value"><span id="controlTemp">--</span><span class="metric-unit" id="tempUnit">°C</span></div><div class="metric-note">LCD <span id="temp">--</span> · <span id="targetCaption">Target</span> <span id="targetLabel">--</span></div></div>
      <div class="metric humidity"><div class="metric-label">Humidity</div><div class="metric-value"><span id="rh">--</span><span class="metric-unit">%</span></div><div id="keepState" class="metric-note">Keep-dry off</div></div>
      <div class="metric heat"><div class="metric-label">Heater duty</div><div class="metric-value"><span id="heater">0</span><span class="metric-unit">%</span></div><div id="fan" class="metric-note">Fan off</div></div>
      <div class="metric"><div class="metric-label">Remaining</div><div class="metric-value" id="remaining">--:--:--</div><div id="mode" class="metric-note">standby</div></div>
      <div class="metric"><div id="controllerOutputLabel" class="metric-label">Controller output</div><div class="metric-value"><span id="requestedPct">0</span><span class="metric-unit">%</span></div><div id="integralSummary" class="metric-note">Integral duty unavailable</div></div>
    </section>

    <section class="air-insights" aria-label="Derived drying telemetry">
      <div class="air-insight"><div class="air-insight-label">Absolute humidity</div><div class="air-insight-value"><span id="absoluteHumidity">--</span> g/m³</div></div>
      <div class="air-insight"><div class="air-insight-label">Dew point</div><div class="air-insight-value"><span id="dewPoint">--</span> <span id="dewUnit">°C</span></div></div>
      <div class="air-insight"><div class="air-insight-label">Moisture trend · 15 min</div><div class="air-insight-value" id="moistureTrend">Collecting data</div></div>
      <div class="air-insight"><div class="air-insight-label">Drying state</div><div class="air-insight-value" id="dryingState">Idle</div></div>
      <div class="air-insight"><div class="air-insight-label">Last completion</div><div class="air-insight-value" id="completionReason">None</div></div>
    </section>

    <section class="session-strip hidden" id="sessionStrip" aria-label="Session timing">
      <div class="strip-row">
        <div><strong id="finishTime"></strong><small id="timerDetail"></small></div>
        <div class="quick-add" id="quickAdd" aria-label="Extend this timer">
          <button class="btn" data-min="15">+15 min</button><button class="btn" data-min="30">+30 min</button><button class="btn" data-min="60">+60 min</button>
        </div>
      </div>
      <div id="smartGrid" class="smart-grid hidden">
        <div class="smart-cell"><span>Minimum run time</span><b id="minimumText"></b><progress id="minimumBar" aria-label="Minimum run time"></progress></div>
        <div class="smart-cell"><span>Temperature</span><b id="settledText"></b><span>Within ±0.8 °C for 5 min</span></div>
        <div class="smart-cell"><span>Air moisture trend</span><b id="trendText"></b><span id="trendLimit"></span></div>
        <div class="smart-cell"><span>Continuous stability</span><b id="stableText"></b><progress id="stableBar" aria-label="Continuous stability"></progress></div>
      </div>
    </section>
    <section class="session-strip" id="advancedPanel">
      <div class="strip-row"><strong>PI output · live</strong><small><span style="color:var(--violet)">Requested</span> / <span style="color:var(--lime)">Executed</span> · <span>Last 120 updates</span></small></div>
      <canvas id="piPlot" aria-label="Requested and executed duty"></canvas><div class="advanced-grid" id="advancedGrid"></div>
    </section>
    <section id="guide" class="guide hidden" aria-label="Dashboard setup">
      <span class="section-kicker" id="guideStep"></span>
      <strong id="guideTitle" tabindex="-1"></strong>
      <div id="guideCheck"><p id="checkSummary"></p><p>Confirm the displayed temperature and humidity look plausible. If readings are missing or unexpected, check the installation before starting. This check does not exercise the heater or fan.</p></div>
      <div id="guideLook"><p>Saved in this browser only.</p>
        <div id="preferences">
          <label>Dryer name<input id="dryerName" maxlength="24" placeholder="SUNLU S2"></label>
          <label>Language<select id="language"><option value="en">English</option><option value="de">Deutsch</option></select></label>
          <label>Display units<select id="units"><option value="C">Celsius</option><option value="F">Fahrenheit</option></select></label>
          <label>Theme schedule<select id="night"><option value="off">Use header setting</option><option value="on">Dark from 20:00 to 07:00</option></select></label>
          <label>Temperature line<input type="color" id="tempColor" value="#eb8351"></label>
          <label>Humidity line<input type="color" id="rhColor" value="#9e70eb"></label>
          <label>Heater line<input type="color" id="heatColor" value="#379ab0"></label>
          <label>Rated heater watts (optional)<input type="number" id="watts" min="0" max="500" step="1" placeholder="For energy estimate"></label>
        </div>
        <div class="choice-row"><label><input id="customColors" type="checkbox"> Use custom graph colors</label></div>
        <div id="cardChoices" class="choice-row"></div>
        <p>Move a section to the top</p><div id="panelOrder"></div>
        <label>Accent <select id="accent"><option value="lime">Lime</option><option value="ocean">Ocean</option><option value="amber">Amber</option></select></label>
        <label>Opening graph <select id="openingRange"><option value="live">Live</option><option value="900">15 min</option><option value="3600">1 hour</option><option value="full">Full session</option></select></label>
        <label><input id="showAir" type="checkbox" checked> Show air insights</label>
      </div>
      <div id="guideProgram"><p id="guideProfile"></p><p>Check your filament and spool temperature limits. Use Edit in Programs to review the target, duration, Smart Dry and keep-dry settings. Finishing setup does not start the dryer.</p></div>
      <div class="guide-nav"><button class="btn" id="guideBack">Back</button><button class="btn primary" id="guideNext">Next</button><button class="btn" id="guideClose">Dismiss</button></div>
    </section>
    <section class="graph-panel">
      <div class="graph-head">
        <h2>Drying graph</h2>
        <div class="graph-tools">
          <div class="tool-group"><span class="tool-label">Range</span><div class="segments" id="rangeControls"><button data-range="live" class="active">Live</button><button data-range="900">15 min</button><button data-range="3600">1 h</button><button data-range="full">Full</button></div></div>
          <div class="tool-group"><span class="tool-label">Temperature scale</span><div class="segments" id="scaleControls"><button data-scale="auto" class="active">Auto</button><button data-scale="focus">±1 °C</button><button data-scale="full">Full</button></div></div>
        </div>
      </div>
      <div class="chart-wrap"><canvas id="chart"></canvas><div id="chartTooltip" class="chart-tooltip" aria-hidden="true"></div></div>
      <div class="legend" id="chartLegend">
        <button data-series="temperature"><span class="swatch"></span>Temperature <span id="legendTemp" class="legend-value">-- °C</span></button>
        <button data-series="target"><span class="swatch target"></span>Target <span id="legendTarget" class="legend-value">-- °C</span></button>
        <button data-series="heater"><span class="swatch heater"></span>Heater <span id="legendHeater" class="legend-value">-- %</span></button>
        <button data-series="humidity"><span class="swatch rh"></span>Humidity <span id="legendRh" class="legend-value">-- %</span></button>
      </div>
      <div class="timeline-tools">
        <label for="zoom">Zoom</label><select id="zoom"><option value="1">1×</option><option value="2">2×</option><option value="4">4×</option><option value="8">8×</option></select>
        <input aria-label="Pan through session" type="range" min="0" max="1000" value="1000" id="pan" disabled>
        <span id="timelineLabel"></span>
      </div>
      <div id="marks" aria-label="Session timeline"></div>
      <div class="session-controls">
        <div class="field"><label for="graphSession">Graph session</label><select id="graphSession" onchange="loadGraphSessions()"><option value="current">Current / latest run</option></select></div>
        <div class="field"><label for="compareSession">Compare with</label><select id="compareSession" onchange="loadGraphSessions()"><option value="">No comparison</option></select></div>
        <button id="downloadSession" class="btn" onclick="downloadCsv()">Download CSV</button>
        <span id="comparisonLabel" class="comparison-note">Stored sessions appear after a run ends</span>
      </div>
      <details class="session-insights">
        <summary>Session insights</summary>
        <p id="insightContext" class="insight-caption"></p>
        <div class="insight-scroll"><table class="insight-table" aria-label="Session metric comparison"><thead id="insightHead"></thead><tbody id="insightRows"></tbody></table></div>
        <p class="insight-scroll-hint">Swipe table to see all comparison values →</p>
        <details class="help"><summary>How these values are measured</summary>
          <p>Time to target is the first reading at or above the target. Settling is the start of the first five continuous minutes within ±0.8 °C. Mean holding duty is time-weighted over confirmed settled periods after those five minutes. Metrics cover the whole run. Long traces use wider sample intervals.</p>
          <p>Humidity change is end minus start, describing the air inside the dryer, not filament water loss. Final moisture trend requires enough settled readings. A dash means unavailable; target changes and non-drying sessions suppress target-dependent metrics. Comparison differences are selected minus comparison, with no better/worse ranking.</p>
        </details>
      </details>
    </section>

    <details id="life"><summary>Lifetime statistics</summary><div id="lifeGrid"></div>
      <p class="help">Since installation of this feature. Heater and fan totals use commanded output. Enter heater wattage under Customize for estimated energy.</p>
    </details>
    <div class="content-grid">
      <section class="section programs-section">
        <div class="section-head"><h2>Programs</h2><span id="scheduleState" class="section-kicker">No delayed start</span></div>
        <label class="timer-choice"><input type="checkbox" id="atTarget"> Start countdown at target for the next timed web start. After 90 min the timer starts regardless. Smart Dry can still finish early.</label>
        <div class="program-table">
          <div class="program-head"><span>Profile</span><span>Target</span><span>Duration</span><span>LED</span><span>Schedule</span><span>Action</span></div>
          <div id="programRows"></div>
        </div>
        <div class="program-schedule">
          <h3 class="subsection-title">Delayed start</h3>
          <div class="field"><label for="schedule">Local date and time</label><input id="schedule" type="datetime-local"></div>
          <button class="btn" onclick="setSchedule()">Schedule</button><button class="btn" onclick="cmd('cancel_schedule')">Cancel</button>
        </div>
      </section>

      <section class="section led-editor-section">
        <div class="section-head"><h2>Custom LED animation</h2><span class="section-kicker">16 segments · stored on the S3</span></div>
        <div class="led-editor">
          <div id="ledRing" class="led-ring" aria-label="LED ring frame editor"></div>
          <div class="led-editor-controls">
            <div class="led-frame-title"><span>Animation frames</span><strong id="ledFrameTitle">Frame 1 · 0x0000</strong></div>
            <div id="ledFrameStrip" class="led-frame-strip"></div>
            <div class="led-edit-actions"><button class="btn" onclick="addLedFrame()">Add</button><button class="btn" onclick="duplicateLedFrame()">Duplicate</button><button class="btn" onclick="deleteLedFrame()">Delete</button><button class="btn" onclick="clearLedFrame()">Clear</button><button class="btn" onclick="invertLedFrame()">Invert</button></div>
            <div class="led-save-row"><div class="field"><label for="ledFrameDuration">Frame duration</label><select id="ledFrameDuration" onchange="markLedDirty()"><option value="100">100 ms</option><option value="150">150 ms</option><option value="250">250 ms</option><option value="400">400 ms</option><option value="600">600 ms</option><option value="1000">1 second</option></select></div><button class="btn" onclick="previewCustomLed()">Preview draft</button><button class="btn primary" onclick="saveCustomLed()">Save and preview</button><span id="ledDirty" class="led-dirty hidden">Unsaved animation</span></div>
            <p class="help">Click the ring LEDs to build each frame, then add up to 12 frames. Preview runs for 12 seconds without changing a profile. Choose “Custom animation” in any profile to use the saved sequence.</p>
          </div>
        </div>
      </section>

      <section class="section pi-section">
        <div class="section-head"><h2>Temperature control</h2><span class="section-kicker">PI adjusts heater power during each run</span></div>
        <div class="form-grid two"><div class="field"><label for="kp">Proportional gain (Kp)</label><input id="kp" type="number" min="0" max="100" step="0.001" required oninput="markPidDirty()"></div><div class="field"><label for="ki">Integral gain (Ki)</label><input id="ki" type="number" min="0" max="5" step="0.0001" required oninput="markPidDirty()"></div></div>
        <div class="button-row"><button class="btn" onclick="savePid()">Save gains</button><button id="cancelPid" class="btn hidden" onclick="resetPidDraft()">Discard edits</button></div>
        <div id="piBreakdown" class="data-line">PI output unavailable</div>
        <div class="subsection">
          <h3 class="subsection-title">Temperature autotune</h3>
          <p class="help">Autotune is optional. Use it if the dryer overshoots or struggles to hold the target. It heats the dryer during a supervised test of up to 55 minutes. You can review the suggested settings before applying them.</p>
          <div class="form-grid two"><div class="field"><label for="tuneTarget">Tuning target °C</label><input id="tuneTarget" type="number" min="40" max="65" value="50" required oninput="updateAutotuneStart()"></div><div class="button-row"><button id="tuneStart" class="btn primary" disabled aria-describedby="tuneAvailability" onclick="startTune()">Start autotune</button><button id="tuneAbort" class="btn danger hidden" onclick="cmd('abort_autotune')">Stop autotune</button></div></div>
          <p id="tuneAvailability" class="help" role="status">Waiting for dryer status.</p>
          <div id="tuneState" class="data-line">Autotune idle</div>
          <div id="tuneProposal" class="proposal-grid hidden"></div>
          <div id="tuneDecision" class="button-row hidden"><button class="btn primary" onclick="acceptTune()">Accept proposed gains</button><button class="btn" onclick="rejectTune()">Reject proposal</button></div>
        </div>
      </section>

      <section class="section behavior-section">
        <div class="section-head"><h2>Dryer settings</h2></div>
        <div class="button-row"><button class="btn" onclick="showGuide(0,true)">Setup guide</button></div>
        <div id="keyBox" class="field hidden"><label for="commandKey">Command key · this tab only</label><input id="commandKey" type="password" maxlength="64" autocomplete="off"></div>
        <h3 class="subsection-title">Global keep-dry limits</h3>
        <div class="form-grid two"><div class="field"><label for="keepRh">Humidity setpoint % RH</label><input id="keepRh" type="number" min="5" max="80" required></div><div class="field"><label for="keepTemp">Hold temperature °C</label><input id="keepTemp" type="number" min="35" max="60" required></div></div>
        <div class="button-row"><button class="btn" onclick="saveKeepDryLimits()">Save global limits</button></div>
        <p class="help">These limits apply to all programs with keep-dry enabled. Choose what happens after drying in the program editor.</p>
        <div class="subsection">
          <h3 class="subsection-title">Sensor calibration</h3>
          <div class="form-grid two"><div class="field"><label for="calTemp">Temperature offset °C</label><input id="calTemp" type="number" min="-5" max="5" step="0.1"></div><div class="field"><label for="calRh">Humidity offset % RH</label><input id="calRh" type="number" min="-20" max="20" step="0.1"></div></div>
          <div class="button-row"><button class="btn" onclick="saveCalibration()">Save calibration</button></div>
          <p class="help">Applied to control, display, graphs, derived moisture values, MQTT, and Klipper. Compare against a trusted instrument before changing.</p>
        </div>
        <div class="subsection">
          <h3 class="subsection-title">Configuration and alerts</h3>
          <input id="restoreFile" class="hidden" type="file" accept="application/json,.json" onchange="restoreConfiguration(this)">
          <div class="button-row"><button class="btn" onclick="downloadConfiguration()">Download backup</button><button id="restoreButton" class="btn" onclick="$('restoreFile').click()">Restore backup</button><button id="rollbackButton" class="btn danger" onclick="rollbackFirmware()" disabled>Restart previous firmware</button></div>
          <p class="help">Keep this dashboard open and connected to see completion and safety alerts.</p>
          <p class="help">A new OTA image confirms itself only after Wi-Fi, this page, and the SN8 link remain healthy. A failed first boot returns automatically to the previous slot. Manual rollback is available only while the dryer is idle.</p>
        </div>
      </section>

      <section class="section mqtt-section">
        <div class="section-head"><h2>MQTT and Home Assistant</h2><span id="mqttState" class="section-kicker">Disabled</span></div>
        <div class="form-grid">
          <div class="field"><label for="mqttEnabled">MQTT</label><select id="mqttEnabled"><option value="0">Disabled</option><option value="1">Enabled</option></select></div>
          <div class="field"><label for="mqttHost">Broker host or IP</label><input id="mqttHost" maxlength="96" placeholder="192.168.1.10"></div>
          <div class="field"><label for="mqttPort">Port</label><input id="mqttPort" type="number" min="1" max="65535" value="1883"></div>
          <div class="field"><label for="mqttUser">Username</label><input id="mqttUser" maxlength="64" autocomplete="username"></div>
          <div class="field"><label for="mqttPassword">Password</label><input id="mqttPassword" type="password" maxlength="96" autocomplete="new-password" placeholder="Optional"></div>
          <div class="field"><label for="mqttBase">Base topic</label><input id="mqttBase" maxlength="80" placeholder="sunlu_s2/device"></div>
          <div class="field"><label for="mqttDiscovery">Home Assistant discovery prefix</label><input id="mqttDiscovery" maxlength="48" value="homeassistant"></div>
          <div class="field"><label>Password storage</label><label class="check-option"><input id="mqttClearPassword" type="checkbox">Clear saved password</label></div>
        </div>
        <div class="button-row"><button class="btn" onclick="saveMqtt()">Save MQTT settings</button></div>
        <p class="help">Publishes retained state and Home Assistant device discovery, with offline availability through MQTT Last Will. Start, Stop, profile, target, and duration commands are queued through the normal dryer controller. Passwords are stored locally and never returned by the API.</p>
      </section>

      <section class="diagnostics">
        <div class="section-head"><h2>Diagnostics and history</h2><span class="section-kicker">Read-only runtime data</span></div>
        <div class="button-row"><button class="btn" id="report">Download diagnostic report</button></div>
        <p class="help">Includes sensor readings, firmware, counters and recent event codes. Review before sharing. Excludes configuration, names, credentials and network addresses.</p>
        <div class="tabbar"><button id="diagTab" class="active" onclick="tab('diag')">Diagnostics</button><button id="safetyTab" onclick="tab('safety')">Safety events</button><button id="historyTab" onclick="tab('history')">Session history</button></div>
        <div id="diag">
          <div class="diagnostic-grid">
            <div class="diagnostic-item"><div class="diagnostic-label">Raw NTC ADC</div><div id="rawT" class="diagnostic-value">--</div></div>
            <div class="diagnostic-item"><div class="diagnostic-label">Raw RH ADC</div><div id="rawH" class="diagnostic-value">--</div></div>
            <div class="diagnostic-item"><div class="diagnostic-label">SN8 link age</div><div id="linkAge" class="diagnostic-value">--</div></div>
            <div class="diagnostic-item"><div class="diagnostic-label">Wi-Fi RSSI</div><div id="rssi" class="diagnostic-value">--</div></div>
            <div class="diagnostic-item"><div class="diagnostic-label">SN8 uptime</div><div id="sn8Up" class="diagnostic-value">--</div></div>
            <div class="diagnostic-item"><div class="diagnostic-label">ESP uptime</div><div id="espUp" class="diagnostic-value">--</div></div>
            <div class="diagnostic-item"><div class="diagnostic-label">Reset reason</div><div id="resetReason" class="diagnostic-value">--</div></div>
            <div class="diagnostic-item"><div class="diagnostic-label">Firmware</div><div id="firmwareVersion" class="diagnostic-value">--</div></div>
            <div class="diagnostic-item"><div class="diagnostic-label">Firmware build</div><div id="firmwareBuild" class="diagnostic-value">--</div></div>
            <div class="diagnostic-item"><div class="diagnostic-label">Settings schema</div><div id="settingsSchema" class="diagnostic-value">--</div></div>
            <div class="diagnostic-item"><div class="diagnostic-label">OTA slot</div><div id="otaSlot" class="diagnostic-value">--</div></div>
            <div class="diagnostic-item"><div class="diagnostic-label">OTA health</div><div id="otaState" class="diagnostic-value">--</div></div>
            <div class="diagnostic-item"><div class="diagnostic-label">Recovery image</div><div id="otaFallback" class="diagnostic-value">--</div></div>
            <div class="diagnostic-item"><div class="diagnostic-label">SN8 fault / result</div><div id="fault" class="diagnostic-value">--</div></div>
            <div class="diagnostic-item"><div class="diagnostic-label">SPI clock / frames</div><div id="spiStats" class="diagnostic-value">--</div></div>
            <div class="diagnostic-item"><div class="diagnostic-label">ESP CRC / sequence</div><div id="espErrors" class="diagnostic-value">--</div></div>
            <div class="diagnostic-item"><div class="diagnostic-label">SN8 CRC / aborted</div><div id="sn8Errors" class="diagnostic-value">--</div></div>
            <div class="diagnostic-item"><div class="diagnostic-label">Session samples</div><div id="sampleCount" class="diagnostic-value">--</div></div>
            <div class="diagnostic-item"><div class="diagnostic-label">Safety monitor</div><div id="safetyState" class="diagnostic-value">--</div></div>
            <div class="diagnostic-item"><div class="diagnostic-label">Last safety event</div><div id="safetyLastEvent" class="diagnostic-value">--</div></div>
          </div>
        </div>
        <div id="safety" class="hidden table-wrap"><table><thead><tr><th>When</th><th>Warning</th><th>Mode</th><th>Temperature</th><th>Target</th><th>Heater</th><th>SN8 fault</th></tr></thead><tbody id="safetyEvents"></tbody></table><p class="help">These are diagnostic warnings recorded by the ESP32-S3. The independent SN8 heater cut-offs remain the final safety layer.</p></div>
        <div id="history" class="hidden table-wrap"><table><thead><tr><th>Started</th><th>Profile</th><th>Duration</th><th>Temperature</th><th>Humidity</th><th>Target</th><th>Samples</th><th>Result</th></tr></thead><tbody id="sessions"></tbody></table></div>
      </section>
    </div>
  </main>
</div>

<script>
const $=id=>document.getElementById(id);
let config,status,history={samples:[],sessions:[]},safetyHistory={events:[],active:[]},graphHistory=null,comparisonHistory=null,events,sessionEpoch=null,previousMode='standby',lastStreamMessage=0,streamErrorTimer,profileDirty=false,editingProfileIndex=null,scheduledProfileIndex=null,lastSafetySequence=null,safetyRefreshPending=false,lastCompletionSequence=null,lastAlertSafetySequence=null;
let ledFrames=[0],ledSavedFrames=[0],ledFrameIndex=0,ledSavedDuration=250;
let pidDirty=false,noticeTimer,programStarting=false;
const ledModes=['Off','Bounce','Orbit','Reverse orbit','Comet','Heat-up progress','Time remaining','Alternating halves','Solid','Custom animation'];
let chartRange='live',chartScale='auto',chartHover=null,chartGeometry=null;
const seriesVisible={temperature:true,target:true,heater:true,humidity:true};
let colors={};
function syncColors(){const s=getComputedStyle(document.documentElement),v=name=>s.getPropertyValue(name).trim();colors={text:v('--text'),muted:v('--muted'),line:v('--line'),lineSoft:v('--line-soft'),lime:v('--lime'),violet:v('--violet'),target:v('--target'),chart:v('--chart-bg'),crosshair:v('--crosshair')}}
function resolvedTheme(preference){return preference==='auto'?(matchMedia('(prefers-color-scheme:dark)').matches?'dark':'light'):preference}
function applyTheme(preference,persist=true){const hour=new Date().getHours(),theme=$('night').value==='on'?(hour>=20||hour<7?'dark':'light'):resolvedTheme(preference);document.documentElement.dataset.theme=theme;document.documentElement.dataset.themePreference=preference;if(persist)localStorage.setItem('sunlu-s2-theme',preference);document.querySelectorAll('[data-theme-choice]').forEach(b=>b.classList.toggle('active',b.dataset.themeChoice===preference));$('themeColor').content=theme==='dark'?'#080d0f':'#f2f4f0';syncColors();if($('chart'))drawChart()}
function setTheme(preference){$('night').value='off';localStorage.setItem('s2-night','off');applyTheme(preference)}
const themeMedia=matchMedia('(prefers-color-scheme:dark)');themeMedia.addEventListener?.('change',()=>{if(document.documentElement.dataset.themePreference==='auto')applyTheme('auto',false)});
const pad=n=>String(n).padStart(2,'0');
const esc=s=>String(s).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
const formatTime=s=>`${pad(Math.floor(s/3600))}:${pad(Math.floor(s/60)%60)}:${pad(Math.floor(s)%60)}`;
function formatAxisTime(seconds,step){
  const mins=Math.floor(seconds/60),secs=Math.floor(seconds)%60;
  if(step<60&&mins) return `${mins}m ${pad(secs)}s`;
  if(mins>=60) return `${Math.floor(mins/60)}h ${pad(mins%60)}m`;
  return mins?`${mins}m`:`${secs}s`;
}
const stateLabel=s=>tr(String(s||'idle').split('-').map(v=>v.charAt(0).toUpperCase()+v.slice(1)).join(' '));
const ledHex=value=>'0x'+Number(value&65535).toString(16).toUpperCase().padStart(4,'0');
async function api(path,options){
  if(options?.method==='POST'){
    if((stale||Date.now()-lastStreamMessage>6000)&&options.body?.get('action')!=='stop')throw Error('Live readings unavailable');
    if($('commandKey').value)options.headers['X-Dryer-Key']=$('commandKey').value;
  }
  const r=await fetch(path,options),j=await r.json();if(!r.ok)throw Error(j.error||`HTTP ${r.status}`);return j}
async function cmd(action,value,extra={}){try{const body=new URLSearchParams({action,...extra});if(value!==undefined)body.set('value',value);const result=await api('/api/command',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body});$('error').textContent='';clearTimeout(noticeTimer);$('notice').textContent=$('language').value==='de'?(action==='extend'?`Um ${value} min verlängert`:'Befehl angenommen'):action==='extend'?`Added ${value} min`:`${action.replaceAll('_',' ')} accepted`;noticeTimer=setTimeout(()=>{$('notice').textContent=''},3000);renderStatus(result);return result}catch(e){$('notice').textContent='';$('error').textContent=e.message;throw e}}

let extending=false,guideIndex=0;
function updateSessionStrip(s){
  const drying=s.mode==='drying',timed=drying&&s.duration_h>0,d=s.smart_dry;
  $('sessionStrip').classList.toggle('hidden',s.mode!=='paused'&&(!drying||(!timed&&!d?.enabled)));
  if(s.mode==='paused'){
    $('quickAdd').classList.add('hidden');
    $('smartGrid').classList.add('hidden');
    $('finishTime').textContent=tr('Paused')+' · '+(s.duration_h?formatTime(s.remaining_s):tr('No timer'));
    $('timerDetail').textContent=tr('Heating off. Resume continues this session.');
    return;
  }
  $('quickAdd').classList.toggle('hidden',!timed);
  for(const b of $('quickAdd').children)b.disabled=extending||s.remaining_s+Number(b.dataset.min)*60>99*3600;
  const end=new Date(Date.now()+s.remaining_s*1000);
  $('finishTime').textContent=!timed?tr('Smart Dry · No timer'):s.waiting_for_target?tr('Warming to')+' '+tempLabel(s.target_c):tr('Timer ends')+' '+end.toLocaleString($('language').value==='de'?'de-DE':undefined,{weekday:'short',hour:'2-digit',minute:'2-digit'});
  $('timerDetail').textContent=timed&&s.waiting_for_target?'Countdown starts at target or in '+formatTime(Math.max(0,5400-(s.active_s??s.elapsed_s)))+', whichever comes first':d?.enabled?'Smart Dry can finish once all conditions hold':'Extensions apply to this run only';
  $('smartGrid').classList.toggle('hidden',!d?.enabled);
  $('timerDetail').textContent=tr($('timerDetail').textContent);
  if(!drying||!d?.enabled)return;
  const min=d.minimum_hours*3600,stable=d.stable_minutes*60;
  const elapsed=s.active_s??s.elapsed_s??0;
  $('minimumText').textContent=elapsed>=min?'Met':formatTime(min-elapsed)+' '+tr('left');
  $('minimumBar').max=min||1;$('minimumBar').value=min?elapsed:1;
  $('settledText').textContent=d.settled?'Settled':'Waiting';
  $('trendText').textContent=!s.moisture_trend_ready?'Collecting':d.trend_in_range?'In range':'Outside range';
  $('trendLimit').textContent=tr('Within')+' ±'+d.trend_threshold_g_m3_h+' g/m³/h';
  for(const id of ['minimumText','settledText','trendText'])$(id).textContent=tr($(id).textContent);
  $('stableBar').max=stable;$('stableBar').value=d.stable_for_s;
  $('stableText').textContent=formatTime(Math.max(0,stable-d.stable_for_s))+' '+tr('left');
}
$('quickAdd').onclick=async e=>{
  if(!e.target.dataset.min||extending)return;
  extending=true;updateSessionStrip(status);
  try{await cmd('extend',e.target.dataset.min)}catch{}finally{extending=false;updateSessionStrip(status)}
};
function showGuide(i,focus=false){
  guideIndex=i;
  $('guide').classList.remove('hidden');
  $('guideStep').textContent=$('language').value==='de'?'Einrichtung · '+(i+1)+' von 3':'Setup · '+(i+1)+' of 3';
  $('guideTitle').textContent=['Check live readings','Make the dashboard yours','Review your program'][i];
  ['guideCheck','guideLook','guideProgram'].forEach((id,j)=>$(id).classList.toggle('hidden',j!==i));
  $('guideBack').disabled=i===0;
  $('guideNext').textContent=i===2?'Go to programs':'Next';
  translatePage($('guide'));
  if(focus){$('guideTitle').focus();$('guide').scrollIntoView({block:'center'})}
}
function updateGuide(s){
  const ready=!stale&&s.online&&s.sn8_link_age_ms<=250&&!s.sn8_fault&&!s.safety?.warning;
  $('checkSummary').textContent=ready?tr('SN8 connected')+' · '+tempLabel(s.temperature_c)+' · '+s.humidity_rh+'% RH':'Check connection, fault codes and safety events in Diagnostics.';
  const p=config?.profiles.find(p=>p.index===s.active_profile);
  $('guideProfile').textContent=p?p.name+' · '+tempLabel(p.target_c)+' · '+(p.duration_h?p.duration_h+' h':'No timer'):'Choose a program below.';
}
function closeGuide(){
  $('guide').classList.add('hidden');
  localStorage.setItem('s2-guide','done');
}
$('guideClose').onclick=closeGuide;
$('guideBack').onclick=()=>showGuide(guideIndex-1,true);
$('guideNext').onclick=()=>{
  if(guideIndex<2)return showGuide(guideIndex+1,true);
  closeGuide();document.querySelector('.programs-section').scrollIntoView({block:'center'});
};
function applyDashboard(){
  document.documentElement.dataset.accent=$('accent').value;
  document.querySelector('.air-insights').classList.toggle('hidden',!$('showAir').checked);
  applyPreferences();
}
$('guideLook').onchange=e=>{
  localStorage.setItem('s2-'+e.target.id,e.target.type==='checkbox'?String(e.target.checked):e.target.value);
  applyDashboard();
  if(e.target.id==='language'){reorder();showGuide(guideIndex);if(status)renderStatus(status,false)}
  if(e.target.id==='openingRange')selectOpeningRange();
};
function selectOpeningRange(){
  const choice=Array.from($('rangeControls').children).find(b=>b.dataset.range===$('openingRange').value);
  choice?.click();
}
$('report').onclick=async()=>{
  const b=$('report');b.disabled=true;
  try{
    const s=await api('/api/status'),box=await api('/api/black-box');
    const pick=(obj,keys)=>Object.fromEntries(keys.split(' ').map(k=>[k,obj?.[k]]));
    const data={
      build_id:s.build_id,firmware:pick(s.firmware,'version built settings_schema'),
      status:pick(s,'mode online temperature_c humidity_rh target_c heater_duty fan sn8_fault sn8_link_age_ms esp_uptime_s reset_reason spi_transactions spi_sequence_errors spi_response_crc_errors sn8_crc_errors sn8_frame_aborts'),
      storage:pick(s.session_storage,'pending failures saved last_save_ms'),
      timing:pick(s.control_timing,'max_spi_gap_ms gaps_over_100ms gaps_over_250ms gaps_over_1500ms minimum_heap_bytes'),
      safety:pick(s.safety,'warning last_event sequence'),
      black_box:pick(box,'sequence dropped_events'),
      events:box.events.map(e=>pick(e,'sequence event delta'))
    };
    const a=document.createElement('a');
    a.href=URL.createObjectURL(new Blob([JSON.stringify(data,null,2)],{type:'application/json'}));
    a.download='sunlu-s2-diagnostics.json';a.click();setTimeout(()=>URL.revokeObjectURL(a.href),1000);
  }catch(e){$('error').textContent='Diagnostic export failed. '+e.message}finally{b.disabled=false}
};
function renderStatus(s,fresh=true){
  if(s.metrics){history.metrics=s.metrics;if(s.session_started_epoch&&['drying','paused','keep-dry','autotune'].includes(s.mode)){history.target_c=s.target_c;history.started=s.session_started_epoch;}if($('graphSession').value==='current'||$('compareSession').value==='current')renderSessionInsights();}
  if(!status){
    const target=$('tuneTarget');
    target.value=Math.max(Number(target.min),Math.min(Number(target.max),s.target_c));
  }
  status=s;if(fresh)lastStreamMessage=Date.now();
  updateSessionStrip(s);
  updateGuide(s);
  renderRun(s);
  if(sessionEpoch!==null&&s.session_started_epoch!==sessionEpoch&&s.session_started_epoch)history.samples=[];
  sessionEpoch=s.session_started_epoch;
  if(['drying','paused','keep-dry','autotune'].includes(previousMode)&&previousMode!==s.mode)refreshHistory();
  previousMode=s.mode;
  const heating=['drying','paused','keep-dry','autotune'].includes(s.mode);
  const profile=config?.profiles.find(p=>Number(p.index)===Number(s.active_profile));
  $('runState').textContent=heating||s.mode==='delayed'?[stateLabel(s.mode),profile?.name].filter(Boolean).join(' · '):stateLabel(s.mode);
  $('quickStop').classList.toggle('hidden',!heating);
  $('link').textContent=s.online?'SN8 connected':'SN8 offline';$('link').className='status '+(s.online?'ok':'bad');
  updateTemperature(s);$('rh').textContent=s.humidity_rh;
  $('absoluteHumidity').textContent=Number(s.absolute_humidity_g_m3).toFixed(1);$('dewPoint').textContent=displayTemp(s.dew_point_c).toFixed(1);$('dryingState').textContent=stateLabel(s.drying_state);
  $('completionReason').textContent=s.completion&&s.completion.reason!=='none'?stateLabel(s.completion.reason):'None';
  $('moistureTrend').textContent=s.moisture_trend_ready?`${Number(s.moisture_trend_g_m3_h)>=0?'+':''}${Number(s.moisture_trend_g_m3_h).toFixed(2)} g/m³/h`:'Collecting data';
  const heaterPct=Math.round(s.heater_duty*100/255),requestedPct=Math.round(s.pid.requested_duty*100/255),autotuneOutputPct=Math.round(s.heater_duty*100/255);
  $('heater').textContent=heaterPct;$('requestedPct').textContent=s.autotune.active?autotuneOutputPct:requestedPct;
  $('controllerOutputLabel').textContent=s.autotune.active?'Autotune output':'Controller output';
  $('fan').textContent=s.fan?(s.fan_cooldown_active?'Fan cooldown':'Fan on'):'Fan off';$('remaining').textContent=s.mode==='drying'&&s.duration_h===0?'No timer':formatTime(s.remaining_s);$('mode').textContent=stateLabel(s.mode);
  $('keepState').textContent=s.keep_dry?'Keep-dry enabled':'Keep-dry off';
  $('integralSummary').textContent=s.autotune.active?`Fixed step ${s.autotune.step_duty}/255 · normal PI paused`:`Integral ${Number(s.pid.integral_duty).toFixed(1)}/255`;
  $('rawT').textContent=s.raw_temperature_adc;$('rawH').textContent=s.raw_humidity_adc;$('linkAge').textContent=s.sn8_link_age_ms+' ms';$('rssi').textContent=s.wifi_rssi+' dBm';
  $('sn8Up').textContent=s.sn8_uptime_s+' s';$('espUp').textContent=s.esp_uptime_s+' s';$('resetReason').textContent=s.reset_reason;$('fault').textContent=`${s.sn8_fault} / ${s.sn8_process_result}`;
  const fw=s.firmware||{};$('firmwareVersion').textContent=fw.version||'unknown';$('firmwareBuild').textContent=[fw.built,s.build_id].filter(Boolean).join(' · ');$('settingsSchema').textContent=fw.settings_schema??'unknown';
  const recovery=s.ota_recovery||{};$('otaSlot').textContent=recovery.running_slot||'unknown';$('otaState').textContent=recovery.state==='validating'?`Validating · ${recovery.validation_deadline_s||0}s safety deadline`:recovery.state||'unknown';$('otaFallback').textContent=recovery.rollback_available?`${recovery.fallback_slot} · ${recovery.fallback_build||'previous image'}`:recovery.state==='validating'?'Automatic rollback armed':'Unavailable';$('rollbackButton').disabled=!recovery.rollback_available||programBusy();
  $('spiStats').textContent=`${Math.round(s.spi_clock_hz/1000)} kHz / ${s.spi_transactions}`;$('espErrors').textContent=`${s.spi_response_crc_errors} / ${s.spi_sequence_errors}`;
  $('sn8Errors').textContent=`${s.sn8_crc_errors} / ${s.sn8_frame_aborts}`;$('sampleCount').textContent=s.sample_count;
  const safety=s.safety||{warning:false,state:'unknown',active:[],last_event:'none',sequence:0};
  $('safetyState').textContent=safety.warning?`${safety.active.length} active · ${safety.active.map(stateLabel).join(', ')}`:'All checks OK';$('safetyState').classList.toggle('warning',!!safety.warning);
  $('safetyLastEvent').textContent=safety.last_event&&safety.last_event!=='none'?stateLabel(safety.last_event):'None recorded';
  if(lastSafetySequence===null||Number(safety.sequence)!==Number(lastSafetySequence)){lastSafetySequence=Number(safety.sequence);refreshSafetyEvents()}
  const completion=s.completion||{reason:'none',sequence:0};if(lastCompletionSequence===null)lastCompletionSequence=Number(completion.sequence||0);else if(Number(completion.sequence)>lastCompletionSequence){lastCompletionSequence=Number(completion.sequence);showAlert('Drying finished',stateLabel(completion.reason))}if(lastAlertSafetySequence===null)lastAlertSafetySequence=Number(safety.sequence||0);else if(Number(safety.sequence)>lastAlertSafetySequence){lastAlertSafetySequence=Number(safety.sequence);showAlert('SUNLU S2 safety warning',stateLabel(safety.last_event))}
  if(s.mqtt){$('mqttState').textContent=!s.mqtt.enabled?'Disabled':s.mqtt.connected?'Connected':'Disconnected';$('mqttState').className='section-kicker'+(s.mqtt.connected?' notice':'')}
  $('scheduleState').textContent=s.schedule_epoch?`Starts ${new Date(s.schedule_epoch*1000).toLocaleString()}`:tr('No delayed start');
  const tuneResult=['idle','running','aborted','model timeout','safety timeout','invalid process model','proposal ready','proposal accepted','proposal rejected'][s.autotune.result]||'unknown';
  $('tuneState').textContent=s.autotune.active?`Identifying for ${s.autotune.tune_for_c} °C · ${s.autotune.phase} · output ${s.heater_duty}/255 · ${formatTime(s.autotune.elapsed_s)}`:`Autotune ${tuneResult}`;
  const hasTuneModel=Number(s.autotune.proposed_kp)>0&&Number(s.autotune.process_gain)>0;
  $('tuneProposal').classList.toggle('hidden',!hasTuneModel);
  if(hasTuneModel)$('tuneProposal').innerHTML=`<div class="proposal-item"><div class="proposal-label">Current gains</div><div class="proposal-value">Kp ${Number(s.pid.kp).toFixed(3)} · Ki ${Number(s.pid.ki).toFixed(4)}</div></div><div class="proposal-item"><div class="proposal-label">Proposed gains</div><div class="proposal-value">Kp ${Number(s.autotune.proposed_kp).toFixed(3)} · Ki ${Number(s.autotune.proposed_ki).toFixed(4)}</div></div><div class="proposal-item"><div class="proposal-label">Process model</div><div class="proposal-value">K ${Number(s.autotune.process_gain).toFixed(5)} · L ${Number(s.autotune.dead_time_s).toFixed(1)} s</div></div><div class="proposal-item"><div class="proposal-label">Time constants</div><div class="proposal-value">τ ${Number(s.autotune.tau_s).toFixed(1)} s · λ ${Number(s.autotune.lambda_s).toFixed(1)} s</div></div>`;
  $('tuneDecision').classList.toggle('hidden',!s.autotune.proposal_available);
  $('tuneAbort').classList.toggle('hidden',!s.autotune.active);
  $('tuneTarget').disabled=s.autotune.active||s.autotune.proposal_available;
  if(s.autotune.tune_for_c&&(s.autotune.active||s.autotune.proposal_available))$('tuneTarget').value=s.autotune.tune_for_c;
  updateAutotuneStart();
  $('piBreakdown').innerHTML=`Integral <strong>${Number(s.pid.integral_duty).toFixed(1)}/255</strong> · proportional <strong>${Number(s.pid.correction).toFixed(1)}</strong> · requested <strong>${s.pid.requested_duty}/255</strong>`;
  if(!pidDirty)loadPidValues();
  $('legendTemp').textContent=tempLabel(s.temperature_c);$('legendTarget').textContent=tempLabel(s.target_c);
  $('legendHeater').textContent=`${heaterPct} %`;$('legendRh').textContent=`${s.humidity_rh} %`;
  if(config)config.active_profile=Number(s.active_profile);
  for(const id of ['fan','keepState','link','controllerOutputLabel'])$(id).textContent=tr($(id).textContent);
  updateProgramActions();
  if(stale)updateFreshness();
  drawChart();
}
function ledName(value){return ledModes[Number(value)]||'Unknown'}
function loadCustomLedConfig(c){const a=c.custom_led||{},frames=Array.isArray(a.frames)?a.frames.map(v=>Number(v)&65535).slice(0,12):[];ledFrames=frames.length?frames:[0];ledSavedFrames=[...ledFrames];ledFrameIndex=Math.min(ledFrameIndex,ledFrames.length-1);ledSavedDuration=Math.max(50,Math.min(2000,Number(a.frame_duration_ms)||250));const duration=$('ledFrameDuration');if(![...duration.options].some(o=>Number(o.value)===ledSavedDuration))duration.add(new Option(`${ledSavedDuration} ms`,ledSavedDuration));duration.value=ledSavedDuration;renderLedEditor()}
function ledAnimationDirty(){return Number($('ledFrameDuration').value)!==ledSavedDuration||JSON.stringify(ledFrames)!==JSON.stringify(ledSavedFrames)}
function markLedDirty(){renderLedEditor()}
function renderLedEditor(){ledFrameIndex=Math.max(0,Math.min(ledFrameIndex,ledFrames.length-1));const value=ledFrames[ledFrameIndex]||0;$('ledRing').innerHTML=Array.from({length:16},(_,i)=>`<button class="led-segment${value&(1<<i)?' on':''}" style="--angle:${i*22.5}deg" onclick="toggleLedSegment(${i})" aria-label="LED ${i+1}" aria-pressed="${!!(value&(1<<i))}"></button>`).join('');$('ledFrameStrip').innerHTML=ledFrames.map((frame,i)=>`<button class="frame-chip${i===ledFrameIndex?' active':''}" onclick="selectLedFrame(${i})">${i+1} · ${ledHex(frame)}</button>`).join('');$('ledFrameTitle').textContent=`Frame ${ledFrameIndex+1} of ${ledFrames.length} · ${ledHex(value)}`;$('ledDirty').classList.toggle('hidden',!ledAnimationDirty())}
function selectLedFrame(index){ledFrameIndex=Number(index);renderLedEditor()}
function toggleLedSegment(index){ledFrames[ledFrameIndex]=(ledFrames[ledFrameIndex]^(1<<Number(index)))&65535;renderLedEditor()}
function addLedFrame(){if(ledFrames.length>=12){$('error').textContent='Custom animations support up to 12 frames';return}ledFrames.push(0);ledFrameIndex=ledFrames.length-1;renderLedEditor()}
function duplicateLedFrame(){if(ledFrames.length>=12){$('error').textContent='Custom animations support up to 12 frames';return}ledFrames.splice(ledFrameIndex+1,0,ledFrames[ledFrameIndex]);ledFrameIndex++;renderLedEditor()}
function deleteLedFrame(){if(ledFrames.length===1){ledFrames[0]=0}else{ledFrames.splice(ledFrameIndex,1);ledFrameIndex=Math.min(ledFrameIndex,ledFrames.length-1)}renderLedEditor()}
function clearLedFrame(){ledFrames[ledFrameIndex]=0;renderLedEditor()}
function invertLedFrame(){ledFrames[ledFrameIndex]=(~ledFrames[ledFrameIndex])&65535;renderLedEditor()}
function customLedPayload(){return{frames:ledFrames.join(','),duration_ms:$('ledFrameDuration').value}}
async function previewCustomLed(){await cmd('preview_custom_led',undefined,customLedPayload())}
async function saveCustomLed(){await cmd('custom_led',undefined,customLedPayload());config=await api('/api/config');renderConfig(config)}
function editorHtml(){return `<div class="program-editor"><div class="field"><label for="profileName">Name</label><input id="profileName" maxlength="15" oninput="markProfileDirty()"></div><div class="field"><label for="profileTarget">Target °C</label><input id="profileTarget" type="number" min="35" max="70" oninput="markProfileDirty()"></div><div class="field"><label for="profileDuration">Maximum duration (hours)</label><input id="profileDuration" type="number" min="0" max="99" aria-describedby="profileDurationHelp" oninput="markProfileDirty()"><small id="profileDurationHelp" class="field-help">0 hours = run without a timer.</small></div><div class="field"><label for="profileLed">LED ring</label><select id="profileLed" onchange="markProfileDirty();previewLed()">${ledModes.map((name,index)=>`<option value="${index}">${name}</option>`).join('')}</select></div><div class="field"><label for="profileSmart">Finish when moisture is stable</label><select id="profileSmart" onchange="markProfileDirty()"><option value="0">Off</option><option value="1">On</option></select></div><div class="field"><label for="profileSmartMin">Minimum runtime (hours)</label><input id="profileSmartMin" type="number" min="0" max="24" oninput="markProfileDirty()"></div><div class="field"><label for="profileSmartStable">Stable for (minutes)</label><input id="profileSmartStable" type="number" min="5" max="120" oninput="markProfileDirty()"></div><div class="field"><label for="profileKeepDry">After drying</label><select id="profileKeepDry" onchange="markProfileDirty()"><option value="0">Cool down</option><option value="1">Keep dry</option></select></div><div class="field"><label for="profileCoolMode">Cooldown rule</label><select id="profileCoolMode" onchange="markProfileDirty()"><option value="0">For a set time</option><option value="1">Until temperature</option></select></div><div class="field"><label for="profileCoolMinutes">Cooldown minutes</label><input id="profileCoolMinutes" type="number" min="0" max="60" oninput="markProfileDirty()"></div><div class="field"><label for="profileCoolTemp">Stop fan below °C</label><input id="profileCoolTemp" type="number" min="25" max="60" oninput="markProfileDirty()"></div><div class="field"><label for="profileCoolMax">Cooldown maximum (minutes)</label><input id="profileCoolMax" type="number" min="1" max="60" oninput="markProfileDirty()"></div><div class="program-editor-note">Changing the LED preset previews it for 12 seconds. Extended effects are generated by the S3; the fixed hardware LCD groups them under Run. Smart drying starts evaluating only after the minimum runtime and a settled temperature.</div><div class="program-editor-actions"><span id="profileDirty" class="dirty-state hidden">Unsaved preset changes</span><button class="btn" onclick="saveProfile()">Save changes</button><button class="btn" onclick="cancelProfileEdit()">Cancel</button></div></div>`}
function programBusy(){return status&&['drying','paused','keep-dry','autotune','delayed'].includes(status.mode)}
function canStartProgram(){return !stale&&!status?.recovery&&status?.online&&status.mode==='standby'&&!programStarting}
function showProgramStop(index){return status&&['drying','paused','keep-dry'].includes(status.mode)&&Number(status.active_profile)===Number(index)}
function programActionsHtml(index){
  const stop=showProgramStop(index);
  const edit=editingProfileIndex!==null&&Number(index)===Number(editingProfileIndex)?'<span class="program-editing">Editing</span>':`<button class="btn" onclick="selectProgram(${index})">Edit</button>`;
  return `<button class="btn primary${stop?' hidden':''}" data-action="start" onclick="startProgram(${index})" ${canStartProgram()?'':'disabled'}>Start</button><button class="btn danger${stop?'':' hidden'}" data-action="stop" onclick="cmd('stop')">Stop</button>`+edit;
}
function updateProgramActions(){
  document.querySelectorAll('[data-program-actions]').forEach(el=>{
    const stop=showProgramStop(el.dataset.programActions);
    const startButton=el.querySelector('[data-action="start"]');
    startButton.classList.toggle('hidden',!!stop);
    startButton.disabled=!canStartProgram();
    el.querySelector('[data-action="stop"]').classList.toggle('hidden',!stop);
  });
}
function renderProgramRows(){
  queueMicrotask(()=>translatePage($('programRows')));
  if(!config)return;
  if(scheduledProfileIndex===null)scheduledProfileIndex=Number(config.active_profile);
  $('programRows').innerHTML=config.profiles.map(p=>{
    const selected=editingProfileIndex!==null&&Number(p.index)===Number(editingProfileIndex);
    const scheduled=Number(p.index)===Number(scheduledProfileIndex);
    const duration=p.duration_h===0?'No timer':`${p.duration_h} h`;
    return `<div class="program-item${selected?' selected':''}">
      <div class="program-row">
        <div class="program-identity">
          <button class="program-name" onclick="selectProgram(${p.index})" aria-expanded="${selected}">${esc(p.name)}</button>
          <div class="program-values"><span class="program-value">${p.target_c} °C</span><span class="program-value">${duration}</span></div>
        </div>
        <span class="program-value program-led">${esc(ledName(p.led_mode))}</span>
        <label class="program-schedule-choice">
          <span class="program-schedule-label" aria-hidden="true">Schedule</span>
          <input type="radio" name="scheduledProfile" value="${p.index}" ${scheduled?'checked':''} onchange="selectScheduledProfile(${p.index})">
          <span class="sr-only">Use ${esc(p.name)} for delayed start</span>
        </label>
        <span class="program-row-actions" data-program-actions="${p.index}">${programActionsHtml(p.index)}</span>
      </div>
      ${selected?editorHtml():''}
    </div>`;
  }).join('');
}
function renderConfig(c){config=c;if(editingProfileIndex!==null&&!c.profiles.some(p=>Number(p.index)===Number(editingProfileIndex)))editingProfileIndex=null;if(scheduledProfileIndex===null||!c.profiles.some(p=>Number(p.index)===Number(scheduledProfileIndex)))scheduledProfileIndex=Number(c.active_profile);renderProgramRows();loadProfile();loadCustomLedConfig(c);$('keepRh').value=c.keep_dry_rh;$('keepTemp').value=c.keep_dry_temp_c;$('calTemp').value=Number(c.temperature_offset_c||0).toFixed(1);$('calRh').value=Number(c.humidity_offset_rh||0).toFixed(1);const m=c.mqtt||{};$('mqttEnabled').value=m.enabled?1:0;$('mqttHost').value=m.host||'';$('mqttPort').value=m.port||1883;$('mqttUser').value=m.username||'';$('mqttPassword').value='';$('mqttPassword').placeholder=m.password_set?'Saved · leave blank to keep':'Optional';$('mqttBase').value=m.base_topic||'';$('mqttDiscovery').value=m.discovery_prefix||'homeassistant';$('mqttClearPassword').checked=false;$('mqttState').textContent=!m.enabled?'Disabled':m.connected?'Connected':'Disconnected'}
function activeProfile(){return config.profiles.find(p=>Number(p.index)===Number(editingProfileIndex))||config.profiles[0]}
function loadProfile(){const p=activeProfile();if(!$('profileName'))return;$('profileName').value=p.name;$('profileTarget').value=p.target_c;$('profileDuration').value=p.duration_h;$('profileLed').value=p.led_mode;$('profileSmart').value=p.smart_dry_enabled?1:0;$('profileSmartMin').value=p.smart_dry_minimum_h;$('profileSmartStable').value=p.smart_dry_stable_minutes;$('profileKeepDry').value=p.keep_dry_after?1:0;$('profileCoolMode').value=p.fan_cooldown_mode;$('profileCoolMinutes').value=p.fan_cooldown_minutes;$('profileCoolTemp').value=p.fan_cooldown_temp_c;$('profileCoolMax').value=p.fan_cooldown_max_minutes;profileDirty=false;$('profileDirty').classList.add('hidden');if(!status||(!status.autotune.active&&!status.autotune.proposal_available)){
  const target=$('tuneTarget');
  target.value=Math.max(Number(target.min),Math.min(Number(target.max),p.target_c));
  updateAutotuneStart();
}}
function markProfileDirty(){const p=activeProfile();profileDirty=$('profileName').value!==p.name||Number($('profileTarget').value)!==Number(p.target_c)||Number($('profileDuration').value)!==Number(p.duration_h)||Number($('profileLed').value)!==Number(p.led_mode)||Number($('profileSmart').value)!==Number(!!p.smart_dry_enabled)||Number($('profileSmartMin').value)!==Number(p.smart_dry_minimum_h)||Number($('profileSmartStable').value)!==Number(p.smart_dry_stable_minutes)||Number($('profileKeepDry').value)!==Number(!!p.keep_dry_after)||Number($('profileCoolMode').value)!==Number(p.fan_cooldown_mode)||Number($('profileCoolMinutes').value)!==Number(p.fan_cooldown_minutes)||Number($('profileCoolTemp').value)!==Number(p.fan_cooldown_temp_c)||Number($('profileCoolMax').value)!==Number(p.fan_cooldown_max_minutes);$('profileDirty').classList.toggle('hidden',!profileDirty)}
function selectScheduledProfile(index){scheduledProfileIndex=Number(index)}
function selectProgram(index){if(editingProfileIndex!==null&&Number(index)===Number(editingProfileIndex))return;if(profileDirty){$('error').textContent='Save or cancel the current profile changes first';return}editingProfileIndex=Number(index);$('error').textContent='';renderProgramRows();loadProfile()}
async function previewLed(){await cmd('preview_led',$('profileLed').value)}
async function startProgram(index){
  if(!canStartProgram())return;
  programStarting=true;updateProgramActions();
  try{
    await cmd('profile',index);
    if(editingProfileIndex!==null&&Number(index)===Number(editingProfileIndex)&&profileDirty)
      await cmd('program',undefined,{target:$('profileTarget').value,duration:$('profileDuration').value,led:$('profileLed').value});
    await cmd('start',undefined,{at_target:Number($('atTarget').checked)});
    $('atTarget').checked=false;
  }finally{programStarting=false;updateProgramActions()}
}
function cancelProfileEdit(){profileDirty=false;editingProfileIndex=null;$('error').textContent='';renderProgramRows()}
async function saveProfile(){const index=editingProfileIndex;await cmd('save_profile',undefined,{index,name:$('profileName').value,target:$('profileTarget').value,duration:$('profileDuration').value,led:$('profileLed').value});await cmd('profile_behavior',undefined,{index,smart:$('profileSmart').value,minimum_hours:$('profileSmartMin').value,stable_minutes:$('profileSmartStable').value,keep_dry:$('profileKeepDry').value,cooldown_mode:$('profileCoolMode').value,cooldown_minutes:$('profileCoolMinutes').value,cooldown_temp:$('profileCoolTemp').value,cooldown_max_minutes:$('profileCoolMax').value});config=await api('/api/config');profileDirty=false;editingProfileIndex=null;renderConfig(config)}
async function setSchedule(){
  const input=$('schedule');
  if(!input.value){$('error').textContent='Choose a date and time for delayed start.';input.focus();return}
  const epoch=Math.floor(new Date(input.value).getTime()/1000);
  if(!Number.isFinite(epoch)||epoch<=Math.floor(Date.now()/1000)){$('error').textContent='Choose a time in the future.';input.focus();return}
  if(scheduledProfileIndex!==null)await cmd('schedule',epoch,{index:scheduledProfileIndex});
}
async function saveKeepDryLimits(){
  const rh=$('keepRh'),temp=$('keepTemp');
  if(!rh.reportValidity()||!temp.reportValidity())return;
  await cmd('keep_dry_limits',undefined,{rh:rh.value,temp:temp.value});
}
async function saveCalibration(){await cmd('calibration',undefined,{temperature:$('calTemp').value,humidity:$('calRh').value});config=await api('/api/config');renderConfig(config)}
async function saveMqtt(){await cmd('mqtt',undefined,{enabled:$('mqttEnabled').value,host:$('mqttHost').value,port:$('mqttPort').value,username:$('mqttUser').value,password:$('mqttPassword').value,clear_password:$('mqttClearPassword').checked?1:0,base_topic:$('mqttBase').value,discovery_prefix:$('mqttDiscovery').value});config=await api('/api/config');renderConfig(config)}
function showAlert(title,body){title=tr(title);clearTimeout(noticeTimer);$('notice').textContent=`${title}: ${body}`;$('notice').className='notice';}
async function rollbackFirmware(){const r=status&&status.ota_recovery;if(!r||!r.rollback_available){$('error').textContent='No previous firmware image is available';return}const image=`${r.fallback_slot||'previous slot'}${r.fallback_build?' · '+r.fallback_build:''}`;if(!confirm(`Restart the dryer controller using ${image}?\n\nThe heater must remain off. Current settings and session history are preserved.`))return;try{$('error').textContent='';$('notice').textContent='Preparing firmware rollback…';await api('/api/command',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:new URLSearchParams({action:'firmware_rollback',confirm:'ROLLBACK'})});$('notice').textContent='Restarting into the previous firmware…'}catch(e){$('notice').textContent='';$('error').textContent=e.message}}
function downloadConfiguration(){const {api_token,mqtt,...controller}=config;const backup={backup_version:1,exported_at:new Date().toISOString(),firmware:status&&status.firmware||{},controller:{...controller,pid:status&&status.pid||controller.pid},mqtt};const blob=new Blob([JSON.stringify(backup,null,2)],{type:'application/json'}),url=URL.createObjectURL(blob),a=document.createElement('a');a.href=url;a.download=`sunlu-s2-backup-${new Date().toISOString().slice(0,10)}.json`;a.click();setTimeout(()=>URL.revokeObjectURL(url),1000)}
let restoring=false;
async function restoreConfiguration(input){
  if(restoring)return;
  let applied=0;
  try{
    const file=input.files&&input.files[0];if(!file)return;
    const backup=JSON.parse(await file.text()),c=backup.controller;
    validateBackup(backup);
    if(backup.mqtt&&config.mqtt?.password_set&&
       (backup.mqtt.host!==config.mqtt.host||backup.mqtt.port!==config.mqtt.port))
      throw Error('Clear the saved MQTT password before restoring a different broker');
    if(stale||status?.mode!=='standby'||status.recovery)throw Error('Restore requires standby without a pending recovery');
    if(!confirm('Replace settings and all eight programs from this backup?'))return;
    restoring=true;
    const restore=async(action,value,args)=>{
      await cmd(action,value,{...args,restore:1});
      ++applied;
    };
    await restore('custom_led',undefined,{frames:c.custom_led.frames.join(','),duration_ms:c.custom_led.frame_duration_ms||250});
    for(const p of c.profiles){await restore('save_profile',undefined,{index:p.index,name:p.name,target:p.target_c,duration:p.duration_h,led:p.led_mode});
    await restore('profile_behavior',undefined,{index:p.index,smart:p.smart_dry_enabled?1:0,minimum_hours:p.smart_dry_minimum_h,stable_minutes:p.smart_dry_stable_minutes,keep_dry:p.keep_dry_after?1:0,cooldown_mode:p.fan_cooldown_mode,cooldown_minutes:p.fan_cooldown_minutes,cooldown_temp:p.fan_cooldown_temp_c,cooldown_max_minutes:p.fan_cooldown_max_minutes})}await restore('profile',c.active_profile);
    const active=c.profiles.find(p=>Number(p.index)===Number(c.active_profile))||c.profiles[0];
    await restore('keep_dry',undefined,{enabled:active.keep_dry_after?1:0,rh:c.keep_dry_rh,temp:c.keep_dry_temp_c});
    await restore('fan_cooldown',undefined,{mode:active.fan_cooldown_mode,minutes:active.fan_cooldown_minutes,temp:active.fan_cooldown_temp_c,max_minutes:active.fan_cooldown_max_minutes});
    await restore('calibration',undefined,{temperature:c.temperature_offset_c||0,humidity:c.humidity_offset_rh||0});
    if(c.pid)await restore('pid',undefined,{kp:c.pid.kp,ki:c.pid.ki,kd:0});
    const m=backup.mqtt;
    if(m)await restore('mqtt',undefined,{enabled:m.enabled?1:0,host:m.host||'',port:m.port||1883,username:m.username||'',password:'',clear_password:0,base_topic:m.base_topic||'',discovery_prefix:m.discovery_prefix||'homeassistant'});
    config=await api('/api/config');renderConfig(config);
    $('notice').textContent='Configuration restored';
  }catch(e){$('error').textContent=(applied?'Partial restore. Review settings. ':'')+e.message}
  finally{restoring=false;input.value=''}
}
function loadPidValues(){if(status){$('kp').value=Number(status.pid.kp).toFixed(3);$('ki').value=Number(status.pid.ki).toFixed(4)}}
function markPidDirty(){pidDirty=true;$('cancelPid').classList.remove('hidden')}
function resetPidDraft(){pidDirty=false;$('cancelPid').classList.add('hidden');loadPidValues()}
async function savePid(){
  if(!$('kp').reportValidity()||!$('ki').reportValidity())return;
  await cmd('pid',undefined,{kp:$('kp').value,ki:$('ki').value,kd:0});
  resetPidDraft();
}
function autotuneUnavailableReason(){
  const target=$('tuneTarget');
  if(!status)return 'Waiting for dryer status.';
  if(status.autotune.active)return 'Autotune is running.';
  if(status.autotune.proposal_available)return 'Review the suggested settings before tuning again.';
  if(status.recovery)return tr('Review the interrupted run first.');
  if(!status.online)return 'Wait for the SN8 to reconnect before tuning.';
  if(status.sn8_fault||status.mode==='fault')return 'Clear the dryer fault before tuning.';
  if(status.mode==='delayed')return 'Cancel the delayed start before tuning.';
  if(status.mode!=='standby')return 'Stop the current run before tuning.';
  if(!target.validity.valid)return `Enter a tuning target from ${target.min} to ${target.max} °C.`;
  const maxStart=Math.min(status.autotune.maximum_start_c??35,target.valueAsNumber-(status.autotune.minimum_delta_c??15));
  if(status.temperature_c>maxStart)return `Cool to ${maxStart} °C or below before tuning for ${target.value} °C.`;
  return '';
}
function updateAutotuneStart(){
  const reason=autotuneUnavailableReason();
  $('tuneStart').disabled=Boolean(reason);
  const message=reason||'Ready to start while you are present.';
  if($('tuneAvailability').textContent!==message)$('tuneAvailability').textContent=message;
}
async function startTune(){if(!autotuneUnavailableReason())await cmd('autotune',$('tuneTarget').value)}
async function acceptTune(){await cmd('accept_autotune')}
async function rejectTune(){await cmd('reject_autotune')}
function tab(name){$('diag').classList.toggle('hidden',name!=='diag');$('safety').classList.toggle('hidden',name!=='safety');$('history').classList.toggle('hidden',name!=='history');$('diagTab').classList.toggle('active',name==='diag');$('safetyTab').classList.toggle('active',name==='safety');$('historyTab').classList.toggle('active',name==='history')}
const safetyEventTime=e=>e.epoch?new Date(e.epoch*1000).toLocaleString():`ESP uptime ${formatTime(e.uptime_s)}`;
function renderSafetyEvents(){const rows=safetyHistory.events||[];$('safetyEvents').innerHTML=rows.length?rows.map(e=>`<tr><td>${esc(safetyEventTime(e))}</td><td>${esc(e.label||stateLabel(e.code))}</td><td>${esc(stateLabel(e.mode))}</td><td>${Number(e.temperature_c).toFixed(1)} °C</td><td>${e.target_c} °C</td><td>${Math.round(Number(e.heater_duty)*100/255)}%</td><td>${e.sn8_fault}</td></tr>`).join(''):'<tr><td colspan="7">No safety warnings recorded.</td></tr>'}
async function refreshSafetyEvents(){if(safetyRefreshPending)return;safetyRefreshPending=true;try{safetyHistory=await api('/api/safety/events');lastSafetySequence=Number(safetyHistory.sequence||0);renderSafetyEvents()}catch(e){$('error').textContent=e.message}finally{safetyRefreshPending=false}}
const resultLabel=v=>['Timer completed','Stopped','Autotune abort','Aborted','Moisture stable','Fault'][Number(v)]||`Result ${v}`;
const sessionLabel=s=>`${s.profile||'Session'} · ${s.started?new Date(s.started*1000).toLocaleString():'unknown time'}`;
const sessionKey=(s,i)=>s.has_samples&&Number(s.id)>0?String(s.id):`summary-${s.started}-${i}`;
function sessionChoices(){return (history.sessions||[]).map((s,i)=>({key:sessionKey(s,i),session:s}))}
function renderSessionControls(){
  const saved=sessionChoices(),primary=$('graphSession'),compare=$('compareSession'),oldPrimary=primary.value||'current',oldCompare=compare.value||'';
  const option=({key,session:s})=>`<option value="${key}">${esc(sessionLabel(s))}${s.has_samples?'':' · Summary only'}</option>`;
  primary.innerHTML=`<option value="current">Current / latest run</option>`+saved.map(option).join('');
  if([...primary.options].some(o=>o.value===oldPrimary))primary.value=oldPrimary;
  const compareOptions=[];if(primary.value!=='current'&&history.metrics?.source==='recorded')compareOptions.push(`<option value="current">Current / latest run</option>`);
  saved.filter(s=>s.key!==primary.value).forEach(s=>compareOptions.push(option(s)));
  compare.innerHTML=`<option value="">No comparison</option>`+compareOptions.join('');if([...compare.options].some(o=>o.value===oldCompare))compare.value=oldCompare;
}
async function sessionSource(key){
  if(key==='current')return history;
  const entry=sessionChoices().find(s=>s.key===key)?.session;
  if(!entry)throw new Error('Session is no longer available');
  return entry.has_samples?await api(`/api/history/session?id=${encodeURIComponent(entry.id)}`):{...entry,samples:[]};
}
const metricNumber=v=>typeof v==='number'&&Number.isFinite(v);
function renderSessionInsights(){
  const a=(graphHistory||history)?.metrics||{},b=comparisonHistory?.metrics||{},compare=!!comparisonHistory;
  const rows=[['Peak temperature','peak_c','°C',1],['Overshoot','overshoot_c','°C',1],['Time to target','time_to_target_s','time',0],['Settling time','settling_s','time',0],['Mean holding duty','mean_holding_duty_pct','%',1],['Holding observed','holding_s','time',0],['Start RH','start_rh','%',0],['End RH','end_rh','%',0],['Start absolute humidity','start_ah_g_m3','g/m³',2],['End absolute humidity','end_ah_g_m3','g/m³',2],['Absolute humidity change','ah_change_g_m3','g/m³',2],['Final moisture trend','final_moisture_trend_g_m3_h','g/m³/h',2]];
  const value=(n,u,d,delta=false)=>!metricNumber(n)?'—':`${delta?(n>0?'+':n<0?'−':''):''}${u==='time'?formatTime(Math.abs(n)):(delta?Math.abs(n):n).toFixed(d)}${u==='time'?'':` ${delta&&u==='%'?'pp':u}`}`;
  $('insightHead').innerHTML=`<tr><th scope="col">Metric</th><th scope="col">Selected</th>${compare?'<th scope="col">Comparison</th><th scope="col">Difference</th>':''}</tr>`;
  $('insightRows').innerHTML=rows.map(([label,key,unit,digits])=>`<tr><th scope="row">${label}</th><td>${value(a[key],unit,digits)}</td>${compare?`<td>${value(b[key],unit,digits)}</td><td>${value(metricNumber(a[key])&&metricNumber(b[key])?a[key]-b[key]:null,unit,digits,true)}</td>`:''}</tr>`).join('');
  const describe=(m,prefix)=>`${prefix}: ${m.source==='legacy'?'older summary; humidity estimated from saved endpoints':m.source==='recorded'?'whole-run readings':'no recorded session'}${m.target_changed?'; target changed':''}${m.normal_drying===false?'; non-drying session':''}${m.has_gaps?'; readings contain gaps; last valid endpoints shown':''}`;
  $('insightContext').textContent=describe(a,'Selected')+(compare?' · '+describe(b,'Comparison'):'');
}
function renderHistory(){
  history.samples=history.samples||[];
  $('sessions').innerHTML=(history.sessions||[]).map(s=>`<tr><td>${s.started?new Date(s.started*1000).toLocaleString():'n/a'}</td><td>${esc(s.profile||'Legacy')}</td><td>${formatTime(s.duration_s)}</td><td>${s.start_c} → ${s.end_c} °C</td><td>${s.start_rh} → ${s.end_rh}%</td><td>${s.target_c} °C</td><td>${s.has_samples?'Saved':'Summary only'}</td><td>${resultLabel(s.result)}</td></tr>`).join('');
  renderSessionControls();
}
let sessionLoadSequence=0;
async function loadGraphSessions(){
  const sequence=++sessionLoadSequence;
  try{
    renderSessionControls();const primary=$('graphSession').value,compare=$('compareSession').value;
    const selected=await sessionSource(primary),comparison=compare?await sessionSource(compare):null;
    if(sequence!==sessionLoadSequence)return;
    graphHistory=selected;comparisonHistory=comparison;
    if(primary!=='current'||compare){chartRange='full';[...$('rangeControls').children].forEach(v=>v.classList.toggle('active',v.dataset.range==='full'))}
    $('downloadSession').disabled=!(graphHistory?.samples||[]).length;
    $('comparisonLabel').textContent=comparisonHistory?`${graphHistory.profile||'Current'} compared with ${comparisonHistory.profile||'Current'}`:`${graphHistory.profile||'Current'} · ${(graphHistory.samples||[]).length} samples`;
    $('comparisonLabel').classList.toggle('active',!!comparisonHistory);renderSessionInsights();hideTooltip();drawChart();
  }catch(e){$('error').textContent=e.message}
}
function downloadCsv(){const id=$('graphSession').value==='current'?0:$('graphSession').value;location.href=`/api/history/csv?id=${encodeURIComponent(id)}`}
let historyLoading=false;
async function refreshHistory(){
  if(historyLoading)return;
  historyLoading=true;
  try{history=await api('/api/history');renderHistory();await loadGraphSessions()}
  catch(e){$('error').textContent=e.message}
  finally{historyLoading=false}
}

function visibleSamples(source){
  const all=source?.samples||[];if(!all.length)return [];
  const end=all.at(-1)[0];let seconds=Infinity;if(chartRange==='live')seconds=300;else if(chartRange!=='full')seconds=Number(chartRange);
  const from=Math.max(all[0][0],end-seconds),zoom=Number($('zoom').value);
  const windowSize=(end-from)/zoom;
  const left=from+(end-from-windowSize)*Number($('pan').value)/1000;
  const visible=all.filter(v=>v[0]>=left&&v[0]<=left+windowSize+.001);
  // Very long runs can have a trace interval longer than the live view.
  if(visible.length<2&&all.length>1){
    const i=all.findIndex(v=>v[0]>=left);
    return all.slice(Math.max(0,i-1),Math.max(0,i-1)+2);
  }
  return visible;
}
function graphTarget(source){return Number(source?.target_c??status?.target_c??50)}
function temperatureBounds(d,target){
  const values=d.map(v=>Number(v[1])).filter(Number.isFinite);
  if(chartScale==='focus')return [target-1,target+1];
  if(chartScale==='full')return [15,75];
  const low=Math.min(target,...values),high=Math.max(target,...values),span=Math.max(.6,high-low),pad=Math.max(.25,span*.18);
  return [Math.floor((low-pad)*10)/10,Math.ceil((high+pad)*10)/10];
}
function roundedRect(ctx,x,y,w,h,r){const rr=Math.min(r,w/2,h/2);ctx.beginPath();ctx.moveTo(x+rr,y);ctx.arcTo(x+w,y,x+w,y+h,rr);ctx.arcTo(x+w,y+h,x,y+h,rr);ctx.arcTo(x,y+h,x,y,rr);ctx.arcTo(x,y,x+w,y,rr);ctx.closePath()}
function drawChart(){
  const c=$('chart'),q=window.devicePixelRatio||1,rect=c.getBoundingClientRect(),cw=Math.max(320,Math.round(rect.width*q)),ch=Math.max(280,Math.round(rect.height*q));
  if(c.width!==cw||c.height!==ch){c.width=cw;c.height=ch}
  const x=c.getContext('2d'),primary=graphHistory||history,d=visibleSamples(primary),compare=visibleSamples(comparisonHistory),all=d.concat(compare),L=58*q,R=52*q,T=40*q,B=42*q,W=c.width-L-R,H=c.height-T-B;
  x.clearRect(0,0,c.width,c.height);x.fillStyle=colors.chart;x.fillRect(0,0,c.width,c.height);
  const target=graphTarget(primary),[minT,maxT]=temperatureBounds(all,target),start=all.length?Math.min(...all.map(v=>v[0])):0,end=all.length?Math.max(start+1,...all.map(v=>v[0])):1,span=end-start;
  const px=v=>L+(v-start)/span*W,pyT=v=>T+(maxT-v)/(maxT-minT)*H,pyP=v=>T+(100-v)/100*H;
  chartGeometry={q,L,R,T,B,W,H,start,end,minT,maxT,data:d,px,pyT,pyP};
  x.lineWidth=q;x.font=`${11*q}px ${getComputedStyle(document.body).fontFamily}`;x.textBaseline='middle';
  for(let i=0;i<=5;i++){
    const yy=T+H*i/5;x.strokeStyle=colors.line;x.beginPath();x.moveTo(L,yy);x.lineTo(L+W,yy);x.stroke();
    const tv=displayTemp(maxT-(maxT-minT)*i/5);x.fillStyle=colors.muted;x.textAlign='right';x.fillText((maxT-minT<=5?tv.toFixed(1):Math.round(tv)),L-9*q,yy);
    x.textAlign='left';x.fillText(String(100-i*20),L+W+9*q,yy);
  }
  const timeDivisions=Math.min(Math.floor(span),rect.width<460?4:6);
  for(let i=0;i<=timeDivisions;i++){
    const xx=L+W*i/timeDivisions;x.strokeStyle=colors.lineSoft;x.beginPath();x.moveTo(xx,T);x.lineTo(xx,T+H);x.stroke();
    const sec=start+span*i/timeDivisions;x.fillStyle=colors.muted;x.textAlign=i===0?'left':i===timeDivisions?'right':'center';x.fillText(formatAxisTime(sec,span/timeDivisions),xx,T+H+21*q);
  }
  x.textBaseline='alphabetic';x.font=`${11*q}px ${getComputedStyle(document.body).fontFamily}`;x.fillStyle=colors.text;x.textAlign='left';x.fillText(tr('Temperature')+' (°'+$('units').value+')',L,T-16*q);x.fillStyle=colors.violet;x.textAlign='right';x.fillText(tr('Percent')+' (%)',L+W,T-16*q);
  const marks=primary?.events||[];
  renderMarks(marks);
  for(const [t] of marks){
    if(t<start||t>end)continue;
    const pos=px(t);
    x.save();x.strokeStyle=colors.muted;x.setLineDash([2*q,4*q]);x.beginPath();x.moveTo(pos,T);x.lineTo(pos,T+H);x.stroke();
    x.fillStyle=colors.lime;x.beginPath();x.arc(pos,T,3*q,0,Math.PI*2);x.fill();x.restore();
  }
  if(!all.length){x.fillStyle=colors.muted;x.textAlign='left';x.fillText('No session samples yet',L+14*q,T+24*q);hideTooltip();return}
  const line=(yy,color,alpha=1)=>{x.save();x.globalAlpha=alpha;x.strokeStyle=color;x.lineWidth=1.5*q;x.setLineDash([6*q,5*q]);x.beginPath();x.moveTo(L,yy);x.lineTo(L+W,yy);x.stroke();x.restore();x.setLineDash([])};
  const plot=(data,value,toY,color,width=2,dash=[],alpha=1)=>{if(!data.length)return;x.save();x.globalAlpha=alpha;x.strokeStyle=color;x.lineWidth=width*q;x.setLineDash(dash.map(v=>v*q));x.lineJoin='round';x.lineCap='round';x.beginPath();data.forEach((v,i)=>{const xx=px(v[0]),yy=toY(value(v));i?x.lineTo(xx,yy):x.moveTo(xx,yy)});x.stroke();x.restore();x.setLineDash([])};
  if(compare.length){const compareTarget=graphTarget(comparisonHistory);if(seriesVisible.target)line(pyT(compareTarget),colors.target,.35);if(seriesVisible.temperature)plot(compare,v=>v[1],pyT,colors.text,1.8,[3,4],.38);if(seriesVisible.heater)plot(compare,v=>v[3]*100/255,pyP,colors.lime,1.5,[2,5],.38);if(seriesVisible.humidity)plot(compare,v=>v[2],pyP,colors.violet,1.5,[2,5],.38)}
  if(seriesVisible.target)line(pyT(target),colors.target);
  if(seriesVisible.temperature)plot(d,v=>v[1],pyT,ink('temp',colors.text),2.2);
  if(seriesVisible.heater)plot(d,v=>v[3]*100/255,pyP,ink('heat',colors.lime),1.8,[5,3]);
  if(seriesVisible.humidity)plot(d,v=>v[2],pyP,ink('rh',colors.violet),1.7,[8,4,2,4]);
  const latest=d.at(-1);if(latest){$('legendTemp').textContent=`${tempLabel(latest[1])}`;$('legendTarget').textContent=`${tempLabel(target)}`;$('legendHeater').textContent=`${Math.round(latest[3]*100/255)} %`;$('legendRh').textContent=`${latest[2]} %`}
  if(chartHover!==null)drawHover(x,chartHover);
}
function drawHover(ctx,index){
  const g=chartGeometry;if(!g||!g.data.length)return;index=Math.max(0,Math.min(g.data.length-1,index));const v=g.data[index],xx=g.px(v[0]),q=g.q;
  ctx.strokeStyle=colors.crosshair;ctx.lineWidth=q;ctx.setLineDash([4*q,4*q]);ctx.beginPath();ctx.moveTo(xx,g.T);ctx.lineTo(xx,g.T+g.H);ctx.stroke();ctx.setLineDash([]);
  const dots=[[g.pyT(v[1]),colors.text],[g.pyP(v[3]*100/255),colors.lime],[g.pyP(v[2]),colors.violet]];
  dots.forEach(([yy,color])=>{ctx.fillStyle=colors.chart;ctx.strokeStyle=color;ctx.lineWidth=2*q;ctx.beginPath();ctx.arc(xx,yy,4*q,0,Math.PI*2);ctx.fill();ctx.stroke()});
  const tip=$('chartTooltip'),heater=Math.round(v[3]*100/255),primary=graphHistory||history;tip.innerHTML=`<div class="tip-time">${formatTime(v[0])}</div><div class="tip-row"><span><i class="tip-dot" style="background:${colors.text}"></i>Temperature</span><strong>${tempLabel(v[1])}</strong></div><div class="tip-row"><span><i class="tip-dot" style="background:${colors.target}"></i>Target</span><strong>${tempLabel(graphTarget(primary))}</strong></div><div class="tip-row"><span><i class="tip-dot" style="background:${colors.lime}"></i>Heater</span><strong>${heater} %</strong></div><div class="tip-row"><span><i class="tip-dot" style="background:${colors.violet}"></i>Humidity</span><strong>${v[2]} %</strong></div>${Number.isFinite(Number(v[4]))?`<div class="tip-row"><span>Absolute humidity</span><strong>${Number(v[4]).toFixed(1)} g/m³</strong></div>`:''}${Number.isFinite(Number(v[5]))?`<div class="tip-row"><span>Dew point</span><strong>${Number(v[5]).toFixed(1)} °C</strong></div>`:''}${v[7]?`<div class="tip-row"><span>Moisture trend</span><strong>${Number(v[6])>=0?'+':''}${Number(v[6]).toFixed(2)} g/m³/h</strong></div>`:''}${v[8]?`<div class="tip-row"><span>Drying state</span><strong>${esc(stateLabel(v[8]))}</strong></div>`:''}`;
  const cssX=xx/q,cssY=Math.min(g.T+g.H-60*q,Math.max(g.T+60*q,g.pyT(v[1])))/q;tip.style.left=`${cssX}px`;tip.style.top=`${cssY}px`;tip.style.transform=cssX>g.L/q+g.W/q*.68?'translate(calc(-100% - 10px),-50%)':'translate(10px,-50%)';tip.classList.add('visible');tip.setAttribute('aria-hidden','false');
}
function hideTooltip(){chartHover=null;$('chartTooltip').classList.remove('visible');$('chartTooltip').setAttribute('aria-hidden','true')}
function chartPointer(e){const g=chartGeometry;if(!g||!g.data.length)return;const r=$('chart').getBoundingClientRect(),x=e.clientX-r.left,plotX=x*g.q;if(plotX<g.L||plotX>g.L+g.W){hideTooltip();drawChart();return}const elapsed=g.start+(plotX-g.L)/g.W*(g.end-g.start);let best=0,dist=Infinity;g.data.forEach((v,i)=>{const delta=Math.abs(v[0]-elapsed);if(delta<dist){dist=delta;best=i}});chartHover=best;drawChart()}
$('chart').addEventListener('pointermove',chartPointer);['pointerleave','pointercancel'].forEach(type=>$('chart').addEventListener(type,()=>{hideTooltip();drawChart()}));
$('rangeControls').addEventListener('click',e=>{const b=e.target.closest('button');if(!b)return;chartRange=b.dataset.range;[...$('rangeControls').children].forEach(v=>v.classList.toggle('active',v===b));hideTooltip();drawChart()});
$('scaleControls').addEventListener('click',e=>{const b=e.target.closest('button');if(!b)return;chartScale=b.dataset.scale;[...$('scaleControls').children].forEach(v=>v.classList.toggle('active',v===b));hideTooltip();drawChart()});
$('chartLegend').addEventListener('click',e=>{const b=e.target.closest('button');if(!b)return;const key=b.dataset.series;seriesVisible[key]=!seriesVisible[key];b.classList.toggle('off',!seriesVisible[key]);drawChart()});
window.addEventListener('resize',drawChart);

function streamHealthy(){clearTimeout(streamErrorTimer);$('stream').textContent=tr('Live stream');$('stream').className='status ok'}
function mergeSample(sample,s){
  const a=history.samples,last=a.at(-1);
  if(last&&sample[0]===last[0]&&s?.sample_count===a.length)return;
  if(s?.sample_count===a.length&&a.length&&sample[0]>last[0])a[a.length-1]=sample;
  else if(s?.sample_count===a.length+1&&(!last||sample[0]>last[0]))a.push(sample);
  else if(!historyLoading)refreshHistory();
}
async function init(){try{applyTheme(document.documentElement.dataset.themePreference||'auto',false);config=await api('/api/config');renderConfig(config);refreshHistory();api('/api/status').then(s=>{if(!status)renderStatus(s)}).catch(e=>{if(!status)$('error').textContent=e.message});events=new EventSource(`http://${location.hostname}:81/events?token=${encodeURIComponent(config.api_token)}`);events.onopen=()=>{$('stream').textContent=tr('Connected')};events.onmessage=e=>{streamHealthy();const m=JSON.parse(e.data);if(m.status)renderStatus(m.status);if(m.sample){mergeSample(m.sample,m.status);if($('graphSession').value==='current')graphHistory=history;if($('compareSession').value==='current')comparisonHistory=history;drawChart()}};events.onerror=()=>{clearTimeout(streamErrorTimer);streamErrorTimer=setTimeout(()=>{if(Date.now()-lastStreamMessage>5000){$('stream').textContent='Stream reconnecting';$('stream').className='status bad'}},5000)};setInterval(()=>{if(lastStreamMessage&&Date.now()-lastStreamMessage>6000){$('stream').textContent='Stream stalled';$('stream').className='status bad'}},2000)}catch(e){$('error').textContent=e.message}}
let stale=true;
const charts=[],cards=[...document.querySelectorAll('.metric')];
const sectionMap={Readings:'.telemetry',Air:'.air-insights',Timer:'#sessionStrip',Graph:'.graph-panel',Statistics:'#life',Programs:'.content-grid'};
const order=(localStorage.getItem('s2-order')||'').split(',').filter(k=>Object.hasOwn(sectionMap,k));
const sections=[...new Set([...order,...Object.keys(sectionMap)])];
function reorder(){
  $('panelOrder').replaceChildren();
  for(const name of sections){
    document.querySelector('main').append(document.querySelector(sectionMap[name]));
    const b=document.createElement('button');b.className='btn';b.textContent=tr(name);
    b.onclick=()=>{sections.splice(sections.indexOf(name),1);sections.unshift(name);localStorage.setItem('s2-order',sections.join(','));reorder();drawChart()};
    $('panelOrder').append(b);
  }
}
function ink(key,fallback){return $('customColors').checked?$(key+'Color').value:fallback}
function displayTemp(c){return $('units').value==='F'?Number(c)*1.8+32:Number(c)}
function tempLabel(c){return displayTemp(c).toFixed(1)+' °'+$('units').value}
function updateTemperature(s){
  $('controlTemp').textContent=displayTemp(s.temperature_c).toFixed(1);
  $('tempUnit').textContent=$('dewUnit').textContent='°'+$('units').value;
  $('temp').textContent=tempLabel(s.lcd_temperature_c);
  $('targetLabel').textContent=tempLabel(s.target_c);
  $('dewPoint').textContent=displayTemp(s.dew_point_c).toFixed(1);
}
function applyPreferences(){
  $('dryerTitle').textContent=document.title=$('dryerName').value.trim()||'SUNLU S2';
  document.body.dataset.layout=$('layout').value;
  cards.forEach((card,i)=>card.classList.toggle('hidden',!$('card'+i).checked&&$('layout').value!=='compact'));
  if(status){updateTemperature(status);renderStats(status);updateSessionStrip(status)}
  applyTheme(document.documentElement.dataset.themePreference||'auto',false);
  for(const [series,key,base] of [['temperature','temp',colors.text],['humidity','rh',colors.violet],['heater','heat',colors.lime]]){
    const sw=document.querySelector('[data-series="'+series+'"] .swatch');
    sw.style.backgroundColor=ink(key,base);sw.style.borderColor=ink(key,base);
  }
  translatePage();
  if($('language').value==='de'&&$('notice').textContent.endsWith(' accepted'))$('notice').textContent='Befehl angenommen';
}
function updateFreshness(){
  const old=stale;
  stale=!status?.online||status.sn8_link_age_ms>2500||Date.now()-lastStreamMessage>6000;
  document.body.classList.toggle('stale',stale);
  $('staleBox').classList.toggle('hidden',!stale);
  $('staleBox').textContent=tr('Readings unavailable or stale. Commands locked except Stop.');
  for(const area of document.querySelectorAll('.content-grid,.session-strip,#recoveryBox')){
    for(const el of area.querySelectorAll('button,input,select')){
      if(el.matches('[data-action=stop],#report,#commandKey,#diagTab,#safetyTab,#historyTab'))continue;
      if(stale&&!el.disabled){el.dataset.stale='1';el.disabled=true}
      if(!stale&&el.dataset.stale){delete el.dataset.stale;el.disabled=false}
    }
  }
  $('pauseRun').disabled=stale;
  if(old!==stale)updateProgramActions();
  if(stale){
    $('stream').className='status bad';
    $('stream').textContent=tr('Stale');
  }
}
setInterval(updateFreshness,1000);
function renderRun(s){
  updateFreshness();
  $('keyBox').classList.toggle('hidden',!s.command_key_required);
  $('restoreButton').disabled=restoring||stale||s.mode!=='standby'||!!s.recovery;
  $('saveHealth').textContent=s.checkpoint_error?tr('Checkpoint save failed'):'';
  $('pauseRun').classList.toggle('hidden',!['paused','drying'].includes(s.mode));
  $('pauseRun').textContent=tr(s.mode==='paused'?'Resume':'Pause');
  $('recoveryBox').classList.toggle('hidden',!s.recovery);
  if(s.recovery){
    const r=s.recovery;
    $('recoveryInfo').textContent=[config.profiles[r.profile]?.name,tempLabel(r.target_c),r.remaining_s?formatTime(r.remaining_s)+' '+tr('Remaining'):tr('No timer'),formatTime(r.active_s)+' '+tr('Elapsed')].join(' · ');
    $('recoverRun').disabled=stale||s.mode!=='standby';
  }
  if(s.events)history.events=s.events;
  renderStats(s);
  if(s.session_started_epoch!==sessionEpoch)charts.length=0;
  charts.push([s.pid.requested_duty,s.executor_outputs?.heater_duty??s.heater_duty]);
  if(charts.length>120)charts.shift();
  if($('layout').value==='advanced')drawPi();
}
function drawPi(){
  const c=$('piPlot'),ctx=c.getContext('2d');
  c.width=c.clientWidth*2;c.height=200;
  ctx.strokeStyle=colors.line;ctx.lineWidth=1;
  for(const y of [5,100,195]){ctx.beginPath();ctx.moveTo(0,y);ctx.lineTo(c.width,y);ctx.stroke()}
  ctx.lineWidth=3;
  for(let i=0;i<2;i++){
    ctx.strokeStyle=i?colors.lime:colors.violet;ctx.setLineDash(i?[6,6]:[]);
    ctx.beginPath();charts.forEach((v,j)=>ctx.lineTo(c.width*j/Math.max(1,charts.length-1),195-190*v[i]/255));ctx.stroke();
  }
}
function cells(id,items){
  const html=items.map(([name,value])=>'<div>'+esc(tr(name))+'<b>'+esc(value)+'</b></div>').join('');
  if($(id).innerHTML!==html)$(id).innerHTML=html;
}
function renderStats(s){
  cells('advancedGrid',[['Raw NTC ADC',s.raw_temperature_adc],['Raw RH ADC',s.raw_humidity_adc],['Max SPI gap',s.control_timing?.max_spi_gap_ms+' ms'],['CRC / sequence',s.spi_response_crc_errors+' / '+s.spi_sequence_errors]]);
  const l=s.lifetime;
  if(!l)return;
  const h=t=>(t/3600).toFixed(2)+' h',w=Number($('watts').value);
  const favorite=l.profiles.indexOf(Math.max(...l.profiles));
  cells('lifeGrid',[['Drying',h(l.drying_s)],['Completed',l.completed],['Heater equivalent',h(l.heater_s)],['Fan',h(l.fan_s)],['Most used',l.completed?config.profiles[favorite]?.name:'—'],['Mean warm-up',l.warmup_s==null?'—':formatTime(l.warmup_s)],['Heater estimate',w>0&&w<=500?(l.heater_s*w/3600000).toFixed(3)+' kWh':'—']]);
}
$('pauseRun').onclick=()=>cmd(status.mode==='paused'?'resume':'pause').catch(()=>{});
$('recoverRun').onclick=()=>{if(confirm(tr('Start heating from this checkpoint?')))cmd('recover').catch(()=>{})};
$('discardRun').onclick=()=>{if(confirm(tr('Discard the interrupted run?')))cmd('discard').catch(()=>{})};
$('layout').onchange=()=>{localStorage.setItem('s2-layout',$('layout').value);applyDashboard();if($('layout').value==='advanced')drawPi()};
function monitorMode(active){
  document.body.classList.toggle('monitor',active);
  $('monitor').textContent=tr(active?'Exit fullscreen':'Fullscreen');
  drawChart();
}
$('monitor').onclick=async()=>{
  const active=!document.body.classList.contains('monitor');
  monitorMode(active);
  try{if(active)await document.documentElement.requestFullscreen?.();else if(document.fullscreenElement)await document.exitFullscreen()}catch{}
};
document.addEventListener('fullscreenchange',()=>monitorMode(!!document.fullscreenElement));
document.addEventListener('keydown',e=>{if(e.key==='Escape')monitorMode(false)});
$('zoom').onchange=()=>{$('pan').disabled=$('zoom').value==='1';hideTooltip();drawChart()};
$('pan').oninput=()=>{hideTooltip();drawChart()};
let markSignature='';
function renderMarks(events){
  const signature=JSON.stringify(events)+$('language').value+$('units').value;
  if(signature===markSignature)return;
  markSignature=signature;
  $('timelineLabel').textContent=events.length?tr('Session timeline'):'';
  $('marks').replaceChildren();
  for(const [time,kind,val] of events){
    const label=tr(['Started','Target reached','Target','Extended','Paused','Resumed','Timer ended','Moisture stable','Stopped','Fault','Recovered','Warning'][kind]||'Event');
    const b=document.createElement('button');b.className='btn';
    const stamp=document.createElement('time');stamp.textContent=formatTime(time);
    b.append(stamp,' '+label+([0,1,2].includes(kind)?' '+tempLabel(val):kind===3?' +'+val+' min':''));
    b.onclick=()=>{
      const a=(graphHistory||history).samples;
      if(!a.length)return;
      document.querySelector('[data-range=full]').click();
      $('zoom').value='4';$('pan').disabled=false;
      $('pan').value=1000*((time-a[0][0])/Math.max(1,a.at(-1)[0]-a[0][0])-.125)/.75;
      drawChart();
    };
    $('marks').append(b);
  }
}
function validateBackup(b){
  const c=b?.controller;
  const check=(ok,key)=>{if(!ok)throw Error('Invalid backup · '+key)};
  const num=(v,min,max,key,whole=true)=>check(Number.isFinite(v)&&(!whole||Number.isInteger(v))&&v>=min&&v<=max,key);
  check(b?.backup_version===1&&c&&Array.isArray(c.profiles)&&c.profiles.length===8,'profiles');
  num(c.active_profile,0,7,'profile');
  num(c.keep_dry_rh,5,80,'humidity');num(c.keep_dry_temp_c,35,60,'keep dry');
  num(c.temperature_offset_c,-5,5,'temperature offset',false);num(c.humidity_offset_rh,-20,20,'humidity offset',false);
  num(c.pid?.kp,0,100,'Kp',false);num(c.pid?.ki,0,5,'Ki',false);num(c.pid?.kd,0,60,'Kd',false);
  const led=c.custom_led;
  check(Array.isArray(led?.frames)&&led.frames.length>=1&&led.frames.length<=12,'LED');
  led.frames.forEach(v=>num(v,0,65535,'frame'));num(led.frame_duration_ms,50,2000,'frame duration');
  const indices=new Set();
  for(const p of c.profiles){
    num(p?.index,0,7,'index');indices.add(p.index);
    check(typeof p.name==='string'&&/^[a-zA-Z0-9 _-]{1,15}$/.test(p.name)&&p.name.trim(),'name');
    num(p.target_c,35,70,'target');num(p.duration_h,0,99,'duration');num(p.led_mode,0,9,'LED');
    check(typeof p.smart_dry_enabled==='boolean'&&typeof p.keep_dry_after==='boolean','behavior');
    num(p.smart_dry_minimum_h,0,24,'minimum');num(p.smart_dry_stable_minutes,5,120,'stability');
    num(p.fan_cooldown_mode,0,1,'fan');num(p.fan_cooldown_minutes,0,60,'cooldown');
    num(p.fan_cooldown_temp_c,25,60,'fan target');num(p.fan_cooldown_max_minutes,1,60,'fan limit');
  }
  check(indices.size===8,'duplicate profile');
  const m=b.mqtt;
  if(m){
    const text=(x,len)=>typeof x==='string'&&new TextEncoder().encode(x).length<=len&&!x.includes('\0');
    const topic=(x,len)=>text(x,len)&&x.trim().replaceAll('/','')&&!/[+#\r\n]/.test(x);
    check(typeof m.enabled==='boolean'&&text(m.host,96)&&(!m.enabled||m.host.trim())&&text(m.username,64)&&topic(m.base_topic,80)&&topic(m.discovery_prefix,48),'MQTT');
    num(m.port,1,65535,'port');
  }
}
const german={
'Filament dryer controller':'Filamenttrockner','Light':'Hell','Dark':'Dunkel','Connected':'Verbunden','Stop':'Stopp','Pause':'Pause','Resume':'Fortsetzen','Paused':'Pausiert','Resumed':'Fortgesetzt','Recovered':'Wiederaufgenommen','Elapsed':'Abgelaufen','Drying':'Trocknen','Standby':'Bereit','Heating':'Aufheizen','Cooling':'Abkühlen','Idle':'Bereit','Fault':'Fehler','Timer ended':'Timer beendet','Target reached':'Ziel erreicht','Extended':'Verlängert','Current temperature':'Temperatur','Humidity':'Feuchte','Heater duty':'Heizleistung','Remaining':'Restzeit','Controller output':'Reglerausgang','Absolute humidity':'Absolute Feuchte','Dew point':'Taupunkt','Moisture trend · 15 min':'Feuchtetrend · 15 min','Drying state':'Trocknungsphase','Last completion':'Letztes Ende','Minimum run time':'Mindestlaufzeit','Temperature':'Temperatur','Air moisture trend':'Feuchtetrend','Continuous stability':'Stabile Phase','Within ±0.8 °C for 5 min':'5 min innerhalb ±0,8 °C','Settled':'Stabil','Collecting':'Messung','In range':'Im Bereich','Outside range':'Außerhalb','Waiting':'Warten','Met':'Erreicht','No timer':'Ohne Timer','No delayed start':'Kein Start geplant','Timer ends':'Timer endet','Warming to':'Aufheizen auf','left':'übrig','Keep-dry off':'Warmhalten aus','Keep-dry enabled':'Warmhalten an','Fan on':'Lüfter an','Fan off':'Lüfter aus','Fan cooldown':'Nachlauf','SN8 connected':'SN8 verbunden','SN8 offline':'SN8 offline','Live stream':'Live-Daten','Readings unavailable or stale. Commands locked except Stop.':'Keine aktuellen Messwerte. Nur Stopp ist verfügbar.',
'Compact':'Kompakt','Advanced':'Erweitert','Fullscreen':'Vollbild','Exit fullscreen':'Vollbild beenden','Customize':'Anpassen','Drying graph':'Trocknungsverlauf','Range':'Zeitraum','Full':'Gesamt','Temperature scale':'Temperaturskala','Target':'Ziel','Heater':'Heizung','Graph session':'Durchlauf','Compare with':'Vergleichen mit','No comparison':'Kein Vergleich','Download CSV':'CSV laden','Session insights':'Auswertung','How these values are measured':'Messverfahren','Programs':'Programme','Profile':'Profil','Duration':'Dauer','Schedule':'Planen','Action':'Aktion','Delayed start':'Startzeit','Local date and time':'Datum und Ortszeit','Cancel':'Abbrechen','Edit':'Bearbeiten','Custom LED animation':'Eigene LED-Animation','Animation frames':'Einzelbilder','Add':'Hinzufügen','Duplicate':'Duplizieren','Delete':'Löschen','Clear':'Leeren','Invert':'Umkehren','Frame duration':'Bilddauer','Preview draft':'Vorschau','Save and preview':'Speichern und anzeigen','Temperature control':'Temperaturregelung','Proportional gain (Kp)':'Proportionalanteil (Kp)','Integral gain (Ki)':'Integralanteil (Ki)','Save gains':'Werte speichern','Discard edits':'Änderungen verwerfen','Temperature autotune':'Reglerabgleich','Start autotune':'Abgleich starten','Stop autotune':'Abgleich stoppen','Accept proposed gains':'Werte übernehmen','Reject proposal':'Vorschlag verwerfen','Dryer settings':'Geräteeinstellungen','Setup guide':'Einrichtung','Global keep-dry limits':'Grenzen für Warmhalten','Sensor calibration':'Sensorkalibrierung','Save calibration':'Kalibrierung speichern','Configuration and alerts':'Konfiguration und Hinweise','Download backup':'Sicherung laden','Restore backup':'Sicherung einspielen','Restart previous firmware':'Vorherige Firmware starten','Diagnostics and history':'Diagnose und Verlauf','Download diagnostic report':'Diagnosebericht laden','Diagnostics':'Diagnose','Safety events':'Warnungen','Session history':'Verlauf','Started':'Start','Samples':'Messpunkte','Result':'Ergebnis','When':'Zeit','Warning':'Warnung','Mode':'Modus','Save MQTT settings':'MQTT speichern','Enabled':'Aktiv','Disabled':'Inaktiv','Username':'Benutzername','Password':'Passwort',
'Lifetime statistics':'Betriebsstatistik','Fan':'Lüfter','Completed':'Abgeschlossen','Heater equivalent':'Heizung bei Volllast','Mean warm-up':'Mittlere Aufheizzeit','Heater estimate':'Heizenergie geschätzt','Most used':'Häufigstes Profil','Session timeline':'Ereignisse','Language':'Sprache','Dryer name':'Gerätename','Accent':'Akzent','Opening graph':'Startansicht','Full session':'Gesamter Lauf','Show air insights':'Luftwerte anzeigen','Back':'Zurück','Next':'Weiter','Dismiss':'Schließen','Go to programs':'Zu den Programmen','Readings':'Messwerte','Air':'Luft','Graph':'Diagramm','Statistics':'Statistik','Move a section to the top':'Bereich nach oben verschieben','Display units':'Anzeigeeinheit','Theme schedule':'Farbschema','Use header setting':'Wie oben eingestellt','Dark from 20:00 to 07:00':'Dunkel von 20 bis 7 Uhr','Temperature line':'Temperaturkurve','Humidity line':'Feuchtekurve','Heater line':'Heizkurve','Use custom graph colors':'Eigene Diagrammfarben','Saved in this browser only.':'Nur in diesem Browser gespeichert.','Check live readings':'Messwerte prüfen','Make the dashboard yours':'Anzeige anpassen','Review your program':'Programm prüfen','Interrupted drying session':'Unterbrochene Trocknung','Resume drying':'Trocknung fortsetzen','Discard':'Verwerfen','Start heating from this checkpoint?':'Mit der gespeicherten Restzeit weiterheizen?','Discard the interrupted run?':'Unterbrochenen Lauf verwerfen?','Checkpoint save failed':'Speichern fehlgeschlagen','Check the spool and dryer before restarting. The timer estimate may differ by five minutes. Recovery starts a new graph.':'Vor dem Start Spule und Gerät prüfen. Die Restzeit kann um fünf Minuten abweichen. Ein neuer Verlauf beginnt.',
'Start countdown at target for the next timed web start. After 90 min the timer starts regardless. Smart Dry can still finish early.':'Beim nächsten Webstart den Timer erst ab Zieltemperatur starten, spätestens nach 90 min. Smart Dry kann früher beenden.',
'Extensions apply to this run only':'Verlängerung nur für diesen Lauf','Smart Dry can finish once all conditions hold':'Smart Dry kann bei erfüllten Bedingungen beenden','Drying finished':'Trocknung beendet','SUNLU S2 safety warning':'SUNLU S2 Warnung'
};
Object.assign(german,{
  "Heating off. Resume continues this session.": "Heizung aus. Fortsetzen führt diesen Lauf weiter.",
  "Stale": "Veraltet",
  "Within": "Innerhalb",
  "Percent": "Prozent",
  "Temperature (°C)": "Temperatur (°C)",
  "Target °C": "Ziel °C",
  "Maximum duration (hours)": "Maximale Dauer (Stunden)",
  "0 hours = run without a timer.": "0 Stunden = ohne Timer.",
  "LED ring": "LED-Ring",
  "Finish when moisture is stable": "Bei stabiler Feuchte beenden",
  "Off": "Aus",
  "On": "Ein",
  "Minimum runtime (hours)": "Mindestlaufzeit (Stunden)",
  "Stable for (minutes)": "Stabil seit (Minuten)",
  "After drying": "Nach dem Trocknen",
  "Cool down": "Abkühlen",
  "Keep dry": "Trocken halten",
  "Cooldown rule": "Nachlaufregel",
  "For a set time": "Feste Dauer",
  "Until temperature": "Bis Zieltemperatur",
  "Cooldown minutes": "Nachlauf (Minuten)",
  "Stop fan below °C": "Lüfter aus unter °C",
  "Cooldown maximum (minutes)": "Maximaler Nachlauf (Minuten)",
  "Unsaved preset changes": "Ungespeicherte Änderungen",
  "Save changes": "Änderungen speichern",
  "Rated heater watts (optional)": "Heizleistung in Watt (optional)",
  "Command key · this tab only": "Steuerschlüssel · nur in diesem Tab",
  "Requested": "Sollwert",
  "Executed": "Istwert",
  "Last 120 updates": "Letzte 120 Messungen",
  "PI output · live": "PI-Ausgang · live",
  "Review the interrupted run first.": "Zuerst den unterbrochenen Lauf prüfen.",
  "Max SPI gap": "Längste SPI-Pause",
  "Raw NTC ADC": "NTC-Rohwert",
  "Raw RH ADC": "Feuchte-Rohwert",
  "CRC / sequence": "CRC / Sequenz",
  "Smart Dry · No timer": "Smart Dry · Ohne Timer",
  "Temperature offset °C": "Temperaturkorrektur °C",
  "Humidity offset % RH": "Feuchtekorrektur % rF",
  "Save global limits": "Grenzen speichern",
  "Hold temperature °C": "Haltetemperatur °C",
  "Humidity setpoint % RH": "Sollfeuchte % rF",
  "Restart previous firmware": "Vorherige Firmware starten",
  "Read-only runtime data": "Betriebsdaten · nur Anzeige",
  "Firmware build": "Firmwarestand",
  "Settings schema": "Konfigurationsschema",
  "SN8 link age": "Letzter SN8-Kontakt",
  "SN8 uptime": "SN8-Laufzeit",
  "ESP uptime": "ESP-Laufzeit",
  "Reset reason": "Neustartgrund",
  "Session samples": "Messpunkte",
  "Safety monitor": "Sicherheitsüberwachung",
  "Last safety event": "Letzte Warnung",
  "Moisture stable": "Feuchte stabil",
  "Moisture Venting": "Feuchte sinkt",
  "Moisture Releasing": "Feuchte steigt",
  "Temperature Settling": "Temperatur stabilisiert sich",
  "Observing Moisture": "Feuchte wird erfasst",
  "Humidity Stable": "Feuchte stabil",
  "Collecting data": "Messung läuft",
  "None": "Keine",
  "Fan cooldown": "Lüfternachlauf",
  "Stored sessions appear after a run ends": "Gespeicherte Läufe erscheinen nach dem Ende",
  "Swipe table to see all comparison values →": "Für weitere Werte nach links wischen →",
  "PI adjusts heater power during each run": "PI regelt die Heizleistung",
  "Keep this dashboard open and connected to see completion and safety alerts.": "Für Meldungen zum Laufende und Warnungen diese Seite geöffnet und verbunden lassen.",
  "Confirm the displayed temperature and humidity look plausible. If readings are missing or unexpected, check the installation before starting. This check does not exercise the heater or fan.": "Temperatur und Luftfeuchte vor dem Start auf Plausibilität prüfen. Diese Prüfung schaltet weder Heizung noch Lüfter ein.",
  "Check your filament and spool temperature limits. Use Edit in Programs to review the target, duration, Smart Dry and keep-dry settings. Finishing setup does not start the dryer.": "Grenzwerte für Filament und Spule beachten. Unter Programme Zielwert, Laufzeit, Smart Dry und Warmhalten prüfen. Die Einrichtung startet den Trockner nicht.",
  "Since installation of this feature. Heater and fan totals use commanded output. Enter heater wattage under Customize for estimated energy.": "Ab Installation dieser Funktion. Die Werte beruhen auf den Steuerbefehlen. Für eine Energieschätzung die Heizleistung unter Anpassen angeben.",
  "Click the ring LEDs to build each frame, then add up to 12 frames. Preview runs for 12 seconds without changing a profile. Choose “Custom animation” in any profile to use the saved sequence.": "LEDs anklicken und bis zu 12 Bilder erstellen. Die Vorschau läuft 12 Sekunden. Im Programm die eigene Animation auswählen.",
  "Autotune is optional. Use it if the dryer overshoots or struggles to hold the target. It heats the dryer during a supervised test of up to 55 minutes. You can review the suggested settings before applying them.": "Optionaler Reglerabgleich bei Überschwingen oder instabiler Temperatur. Der Trockner heizt bis zu 55 Minuten. Während des Tests anwesend bleiben. Die Werte erst nach Prüfung übernehmen.",
  "These limits apply to all programs with keep-dry enabled. Choose what happens after drying in the program editor.": "Die Grenzen gelten für alle Programme mit Warmhalten. Das Verhalten nach dem Trocknen wird im Programm festgelegt.",
  "Applied to control, display, graphs, derived moisture values, MQTT, and Klipper. Compare against a trusted instrument before changing.": "Wirkt auf Regelung, Anzeige, Diagramme, Feuchtewerte, MQTT und Klipper. Vorher mit einem Referenzgerät vergleichen.",
  "Includes sensor readings, firmware, counters and recent event codes. Review before sharing. Excludes configuration, names, credentials and network addresses.": "Enthält Messwerte, Firmware, Zähler und Ereigniscodes. Vor dem Teilen prüfen. Ohne Konfiguration, Namen, Zugangsdaten und Netzwerkadressen.",
  "These are diagnostic warnings recorded by the ESP32-S3. The independent SN8 heater cut-offs remain the final safety layer.": "Diagnosewarnungen des ESP32-S3. Der SN8 überwacht die Abschaltung der Heizung unabhängig.",
  "A new OTA image confirms itself only after Wi-Fi, this page, and the SN8 link remain healthy. A failed first boot returns automatically to the previous slot. Manual rollback is available only while the dryer is idle.": "Die Firmware wird nach stabiler Verbindung mit WLAN, Weboberfläche und SN8 bestätigt. Bei Fehlern wird die vorherige Version gestartet. Manuelle Rückkehr nur im Leerlauf.",
  "Publishes retained state and Home Assistant device discovery, with offline availability through MQTT Last Will. Start, Stop, profile, target, and duration commands are queued through the normal dryer controller. Passwords are stored locally and never returned by the API.": "Sendet Zustand und Geräteerkennung an Home Assistant. MQTT Last Will meldet Verbindungsabbrüche. Befehle laufen über die normale Steuerung. Passwörter bleiben lokal.",
  "Time to target is the first reading at or above the target. Settling is the start of the first five continuous minutes within ±0.8 °C. Mean holding duty is time-weighted over confirmed settled periods after those five minutes. Metrics cover the whole run. Long traces use wider sample intervals.": "Die Aufheizzeit endet beim ersten Erreichen des Zielwerts. Die Einschwingzeit endet zu Beginn der ersten fünf Minuten innerhalb ±0,8 °C. Danach wird die mittlere Heizleistung zeitgewichtet erfasst. Lange Kurven nutzen größere Abstände.",
  "Humidity change is end minus start, describing the air inside the dryer, not filament water loss. Final moisture trend requires enough settled readings. A dash means unavailable; target changes and non-drying sessions suppress target-dependent metrics. Comparison differences are selected minus comparison, with no better/worse ranking.": "Feuchteänderung ist der Endwert minus Startwert der Luft im Gerät. Daraus lässt sich der Wasserverlust des Filaments nicht bestimmen. Fehlende Messwerte erscheinen als Strich. Differenzen sind Auswahl minus Vergleich."
});
function tr(t){return $('language').value==='de'&&Object.hasOwn(german,t)?german[t]:t}
const originalText=new WeakMap();
function translatePage(root=document.body){
  document.documentElement.lang=$('language').value;
  const walk=document.createTreeWalker(root,NodeFilter.SHOW_TEXT);
  for(let n=walk.nextNode();n;n=walk.nextNode()){
    if(n.parentElement.closest('script,style,#dryerTitle,.program-name,#lifeGrid b,option:not([value])'))continue;
    let key=originalText.get(n)||n.data.trim();
    if(!Object.hasOwn(german,key))continue;
    originalText.set(n,key);
    const next=tr(key);
    if(n.data.trim()!==next)n.data=n.data.replace(n.data.trim(),next);
  }
}
cards.forEach((card,i)=>{
  const input=document.createElement('input'),label=document.createElement('label');
  input.id='card'+i;input.type='checkbox';input.checked=true;
  label.append(input,card.querySelector('.metric-label').textContent);$('cardChoices').append(label);
});
for(const el of document.querySelectorAll('#guideLook input,#guideLook select,#layout')){
  const v=localStorage.getItem('s2-'+el.id);
  if(v==null)continue;
  if(el.type==='checkbox')el.checked=v==='true';
  else if(!el.options||Array.from(el.options).some(o=>o.value===v))el.value=v;
}
reorder();
setInterval(()=>{if($('night').value==='on')applyTheme(document.documentElement.dataset.themePreference||'auto',false)},60000);

for(const id of ['accent','openingRange']){
  const v=localStorage.getItem('s2-'+id);
  if(Array.from($(id).options).some(o=>o.value===v))$(id).value=v;
}
$('showAir').checked=localStorage.getItem('s2-showAir')!=='false';
applyDashboard();selectOpeningRange();
if(!localStorage.getItem('s2-guide'))showGuide(0);
init();
</script>
</body>
</html>
)HTML";
