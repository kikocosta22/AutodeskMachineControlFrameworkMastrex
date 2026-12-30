<script lang="ts">
	import { usePollTick } from '$lib/amcf/poll.svelte';
	import { jobProgressPercent } from '$lib/amcf/jobProgress';

	let { page, app }: { page: any; app: any } = $props();
	const poll = usePollTick();

	function walk (modules: any[], found: any[] = []) {
		for (const module of modules || []) {
			found.push(module);
			if (module.modules) walk(module.modules, found);
			if (module.sections) walk(module.sections, found);
		}
		return found;
	}

	function modules () {
		poll.v;
		return walk(page?.modules || []);
	}

	function listRow (listName: string, label: string) {
		const list = modules().find((module) => module.type === 'statuslist' && module.name === listName);
		return (list?.rows || []).find((row: any) => row.label === label) || null;
	}

	function text (listName: string, label: string, fallback = '—') {
		const row = listRow(listName, label);
		const raw = (row?.value ?? '').toString().trim();
		if (row?.display === 'map') {
			const match = (row.maps || []).find((item: any) => (item.value ?? '').toString() === raw);
			if (match?.text) return match.text;
		}
		return raw || fallback;
	}

	function button (caption: string) {
		for (const module of modules()) {
			const match = (module.buttons || []).find((btn: any) =>
				btn.caption === caption || btn.name === caption || btn.event === caption
			);
			if (match) return match;
		}
		return null;
	}

	function fire (caption: string) {
		const btn = button(caption);
		if (btn?.event && app)
			app.triggerUIEvent(btn.event, btn.uuid, {});
	}

	function openBuild (intent: 'viewer' | 'prepare') {
		try { sessionStorage.setItem('mastrex.buildIntent', intent); } catch { /* ignore */ }
		app.changePage('importbuildjob');
	}

	let hour = $derived(new Date().getHours());
	let greeting = $derived(hour < 12 ? 'Good morning,' : hour < 18 ? 'Good afternoon,' : 'Good evening,');
	let filterPa = $derived(text('homeprocesslist', 'ΔP'));
	let oxygen = $derived(text('homeprocesslist', 'O₂'));
	let pressure = $derived(text('homeprocesslist', 'Chamber'));
	let fan = $derived(text('homeprocesslist', 'Fan'));
	let fanSetpoint = $derived(text('homeprocesslist', 'Fan setpoint', ''));
	let door = $derived(text('homedoorlist', 'Door', '—'));
	let jobName = $derived(text('homejoblist', 'Job', ''));
	let jobStatus = $derived(text('homejoblist', 'Status', 'Ready for your next print?'));
	let jobLayers = $derived(text('homejoblist', 'Layers', '—'));
	let jobLayer = $derived(text('homejoblist', 'Layer', '—'));
	let jobExposed = $derived(text('homejoblist', 'Exposed', '—'));
	let jobProgress = $derived(jobProgressPercent(listRow('homejoblist', 'Progress')?.value));
	let idle = $derived(!jobName || /^(idle|ready)$/i.test(jobStatus));
	let doorClosed = $derived(door.toLowerCase().includes('closed') || door === '1');
	let fanHz = $derived(Number.parseFloat(fan));
	let fanOff = $derived(!Number.isFinite(fanHz) || fanHz <= 0.05);
	let plc = $derived(text('homeconnectivitylist', 'PLC', '—'));
	let heartbeat = $derived(text('homeconnectivitylist', 'Heartbeat', '—'));
	let estop = $derived(text('homeconnectivitylist', 'E-stop', '—'));
	let alarms = $derived(text('homeconnectivitylist', 'Alarms', '—'));
	let plcOk = $derived(/connected/i.test(plc));
	let heartbeatOk = $derived(/^ok$/i.test(heartbeat));
	let estopOk = $derived(/^ok$/i.test(estop));
	let alarmsOk = $derived(/none/i.test(alarms));
	let machineURL = $derived.by(() => {
		poll.v;
		const image = modules().find((module) => module.type === 'image');
		if (image?.imageresource && app)
			return app.getImageURL(image.imageresource);
		return '/mastrex/mx150.png';
	});
</script>

<div class="home">
	<header class="greeting">
		<div>
			<p>{greeting}</p>
			<h1>{idle ? 'Ready for your next print?' : jobStatus}</h1>
		</div>
		<div class="status-pills">
			<span class="pill" class:ok={plcOk} class:bad={!plcOk}>PLC {plc}</span>
			<span class="pill" class:ok={heartbeatOk} class:bad={!heartbeatOk}>Heartbeat {heartbeat}</span>
			<span class="pill" class:ok={estopOk} class:bad={!estopOk}>E-stop {estop}</span>
			<span class="pill" class:ok={alarmsOk} class:bad={!alarmsOk}>Alarms {alarms}</span>
		</div>
	</header>

	<div class="tiles">
		<article class="tile filter">
			<div class="tile-top">
				<span>Filter</span>
				<span class="glyph" aria-hidden="true">☰</span>
			</div>
			<strong>{filterPa} <small>Pa</small></strong>
			<p>Pa · filter ΔP</p>
			<div class="segments" aria-hidden="true">
				<span class="on"></span><span></span><span></span><span></span>
			</div>
		</article>
		<article class="tile">
			<span>O₂</span>
			<strong>{oxygen} <small>ppm</small></strong>
		</article>
		<article class="tile">
			<span>Pressure</span>
			<strong>{pressure} <small>Pa</small></strong>
		</article>
		<button class="tile fan" type="button" onclick={() => fire('Fan')}>
			<span>{fanOff ? 'Turn fan on' : 'Fan'}</span>
			<strong>{fan} <small>Hz</small></strong>
			{#if fanSetpoint}
				<small class="setpoint">Setpoint {fanSetpoint} Hz</small>
			{/if}
		</button>
		<button class="tile light" type="button" onclick={() => fire('Light')}>
			<span>Light</span>
			<strong>Chamber</strong>
			<small>Tap to toggle</small>
		</button>
		<article class="tile">
			<span>Door</span>
			<strong>{door}</strong>
		</article>
	</div>

	<section class="job-card">
		<div class="job-top">
			<span>Print job</span>
			<strong>{Math.round(jobProgress)}%</strong>
		</div>
		<p class="job-name">{jobName || 'No job running'}</p>
		<div class="progress-track" aria-hidden="true">
			<span style={`width:${jobProgress}%`}></span>
		</div>
		<div class="job-meta">
			<span>{jobStatus}</span>
			<span>Layer {jobLayer}</span>
			<span>{jobExposed} · {jobLayers} layers</span>
		</div>
	</section>

	<div class="home-actions">
		<button class="print" type="button" onclick={() => openBuild('viewer')}>
			<span aria-hidden="true">▢</span>
			PRINT
		</button>
		<button class="prepare" type="button" onclick={() => openBuild('prepare')}>
			Prepare
		</button>
	</div>

	<div class="home-side">
		<img src={machineURL || '/mastrex/mx150.png'} alt="MX150" />
	</div>

	<div class="door-bar" class:open={!doorClosed} class:closed={doorClosed}>
		<span class="thumb" aria-hidden="true">{doorClosed ? '→' : '●'}</span>
		<span>{doorClosed ? 'No software hold' : 'Door open · keep closed'}</span>
	</div>
</div>

<style>
	.home {
		height: 100%;
		min-height: 0;
		display: grid;
		grid-template-columns: minmax(0, 62fr) minmax(220px, 38fr);
		grid-template-rows: auto minmax(0, 1fr) auto 56px;
		grid-template-areas:
			"greeting machine"
			"telemetry machine"
			"job machine"
			"actions door";
		column-gap: clamp(20px, 2.6vw, 36px);
		row-gap: clamp(12px, 1.8vh, 20px);
		padding: clamp(14px, 2vh, 24px) clamp(16px, 2.6vw, 32px);
		color: #f3f3f3;
	}
	.greeting {
		grid-area: greeting;
		display: flex;
		justify-content: space-between;
		gap: 16px;
		align-items: flex-start;
	}
	.greeting p {
		margin: 0;
		font-size: clamp(22px, 1.9vw, 28px);
		font-weight: 500;
	}
	.greeting h1 {
		margin: 4px 0 0;
		font-size: clamp(15px, 1.3vw, 18px);
		font-weight: 400;
		color: #b7b7b7;
	}
	.status-pills {
		display: flex;
		flex-wrap: wrap;
		justify-content: flex-end;
		gap: 6px;
		max-width: 420px;
	}
	.pill {
		display: inline-flex;
		align-items: center;
		gap: 6px;
		border-radius: 999px;
		padding: 5px 10px;
		font-size: 11px;
		background: #333;
		color: #ddd;
	}
	.pill.ok { background: #1f3d2a; color: #b7f0c4; }
	.pill.bad { background: #4a1f1c; color: #ffb4ab; }
	.tiles {
		grid-area: telemetry;
		display: grid;
		grid-template-columns: 1.4fr 1fr 1fr;
		grid-template-rows: 1fr 1fr;
		gap: 10px;
		min-height: 0;
		align-self: stretch;
	}
	.tile {
		background: #3b3b3b;
		border: 0;
		border-radius: 18px;
		padding: 14px;
		display: flex;
		flex-direction: column;
		justify-content: space-between;
		min-height: 0;
		color: inherit;
		text-align: left;
	}
	.tile span, .tile small, .tile p { color: #cfcfcf; font-size: 13px; }
	.tile strong { font-size: clamp(20px, 1.9vw, 26px); font-weight: 600; line-height: 1; }
	.tile strong small { font-size: 13px; font-weight: 500; margin-left: 4px; }
	.filter {
		grid-row: 1 / span 2;
		background: linear-gradient(165deg, #e23a2c, #c4271c);
		justify-content: flex-start;
		gap: 10px;
	}
	.filter span, .filter small, .filter strong, .filter p { color: #fff; }
	.filter p { margin: 0; color: #ffd7d1; }
	.tile-top { display: flex; justify-content: space-between; }
	.segments {
		display: grid;
		grid-template-columns: repeat(4, 1fr);
		gap: 6px;
		margin-top: auto;
	}
	.segments span {
		height: 6px;
		border-radius: 999px;
		background: #8f1c16;
	}
	.segments .on { background: #fff; }
	.fan, .light { cursor: pointer; }
	.fan .setpoint { text-decoration: underline; }
	.job-card {
		grid-area: job;
		background: #2f2f2f;
		border-radius: 18px;
		padding: 14px 16px;
		display: flex;
		flex-direction: column;
		gap: 8px;
	}
	.job-top {
		display: flex;
		justify-content: space-between;
		align-items: baseline;
	}
	.job-top span { color: #cfcfcf; font-size: 13px; }
	.job-top strong { font-size: 28px; }
	.job-name { margin: 0; color: #f2f2f2; font-size: 15px; }
	.progress-track {
		height: 10px;
		border-radius: 999px;
		background: #1f1f1f;
		overflow: hidden;
	}
	.progress-track span {
		display: block;
		height: 100%;
		background: linear-gradient(90deg, #e23a2c, #f0a15a);
	}
	.job-meta {
		display: flex;
		flex-wrap: wrap;
		gap: 12px;
		color: #bdbdbd;
		font-size: 12px;
	}
	.home-actions {
		grid-area: actions;
		display: flex;
		gap: 10px;
		align-items: center;
	}
	.print, .prepare {
		height: 56px;
		border: 0;
		border-radius: 18px;
		color: #fff;
		font-weight: 700;
		letter-spacing: 0.08em;
		display: inline-flex;
		align-items: center;
		justify-content: center;
		gap: 10px;
	}
	.print {
		width: min(200px, 100%);
		background: linear-gradient(180deg, #e23a2c, #d83120);
	}
	.prepare {
		width: min(140px, 100%);
		background: #3a3a3a;
		letter-spacing: 0.04em;
	}
	.home-side {
		grid-area: machine;
		min-width: 0;
		min-height: 0;
		display: flex;
		align-items: center;
		justify-content: center;
	}
	.home-side img {
		max-width: min(100%, 360px);
		max-height: min(46vh, 420px);
		object-fit: contain;
		filter: drop-shadow(0 14px 24px #0005);
	}
	.door-bar {
		grid-area: door;
		position: relative;
		width: min(100%, 420px);
		height: 56px;
		border-radius: 18px;
		background: #3a3a3a;
		display: grid;
		place-items: center;
		justify-self: center;
		color: #ddd;
		font-size: 14px;
	}
	.door-bar .thumb {
		position: absolute;
		top: 6px;
		bottom: 6px;
		width: 44px;
		border: 1.5px solid currentColor;
		border-radius: 14px;
		display: grid;
		place-items: center;
	}
	.door-bar.closed .thumb { right: 6px; left: auto; }
	.door-bar.open { color: #ffd2cc; }
	.door-bar.open .thumb { left: 6px; }
	@media (max-width: 980px) {
		.home {
			grid-template-columns: 1fr;
			grid-template-areas:
				"greeting"
				"machine"
				"telemetry"
				"job"
				"actions"
				"door";
			overflow: auto;
		}
		.home-side img { max-height: 220px; }
		.tiles { height: auto; }
		.status-pills { justify-content: flex-start; }
	}
</style>
