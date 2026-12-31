<script lang="ts">
	import { onMount, onDestroy } from 'svelte';
	import ModuleFactory from '$lib/amcf/ModuleFactory.svelte';
	import FileArchive from '@lucide/svelte/icons/file-archive';
	import Box from '@lucide/svelte/icons/box';
	import Layers from '@lucide/svelte/icons/layers';
	// @ts-ignore — core JS has no type declarations yet
	import AMCUploadState from '@core/common/AMCImplementation_UploadState.js';
	import { usePollTick } from '$lib/amcf/poll.svelte';
	import { prepareStatus, reportPrepareError, clearPrepareError, requestPrepareStatusRefresh } from '$lib/amcf/prepareStatus.svelte';
	import {
		MATERIALS,
		accumulateLayerGeometry,
		buildHeightCheck,
		calculateNativeReport,
		defaultMachineLimits,
		finishLayerGeometry,
		formatAmount,
		formatCost,
		formatDuration,
		formatLayerRanges,
		layerIsEmpty,
		matchMaterial,
		powderNecessity,
		type LayerGeometry,
		type MachineLimits
	} from '$lib/amcf/printReport';

	let { page, app }: { page: any; app: any } = $props();
	const poll = usePollTick();

	type View = 'library' | 'prepare' | 'convert' | 'report' | 'viewer';
	type Phase = 'start' | 'convert' | 'viewer' | 'report';

	let view = $state<View>('library');
	let frameSrc = $state('');
	let reportSrc = $state('');
	let statusText = $state('Import a job file, an STL or SLC, or a 3MF.');
	let selectedName = $state('');
	let selectedFile: File | null = $state(null);
	let loadedName = $state('');
	let loadedLayers = $state('—');
	let loadedThickness = $state('—');
	let loadedHeight = $state('—');
	let loadedKind = $state('');
	let vulcanJob: any = $state(null);
	let converted3mf = $state(false);
	let prepareSession = $state(false);
	let filenameDraft = $state('');
	let busy = $state(false);
	let powderTimer: ReturnType<typeof setInterval> | null = null;
	let progressTimer: ReturnType<typeof setInterval> | null = null;
	let prepareFrame: HTMLIFrameElement | null = $state(null);
	let fileInput: HTMLInputElement | null = $state(null);
	let threeMfInput: HTMLInputElement | null = $state(null);
	let presets: any[] = $state([]);
	let presetId = $state('');
	let cliMode = $state('parameters');
	let cliUnits = $state('vendor_source_units');
	let pendingExchange: File | null = $state(null);
	let powderNeed = $state('—');
	let powderWarn = $state('');
	let prepareError = $state('');
	let progressPct = $state(0);
	let progressLabel = $state('');
	let progressDetail = $state('');
	let expectedJobName = $state('');
	let progressEpoch = 0;
	let openedExistingBuild = false;
	let startingTool = $state(false);
	let emptyLayers = $state<number[]>([]);
	let emptyLayerScan = $state('');
	let scannedBuild = '';
	let machineLimits = $state<MachineLimits>(defaultMachineLimits());
	let nativeMaterial = $state('');
	let nativeGeometry = $state<LayerGeometry | null>(null);
	let nativeReportStatus = $state('');
	let nativeScanToken = 0;
	let reportLoading = $state(false);
	let reportPct = $state(0);

	let buildSelected = $derived.by(() => {
		poll.v;
		return !!app?.AppContent && walk(page.modules || []).some((module: any) => module.type === 'partlist' && module.details);
	});
	let partDetails = $derived.by(() => {
		poll.v;
		return walk(page.modules || []).find((module: any) => module.type === 'partlist')?.details || null;
	});
	let displayHeight = $derived.by(() => {
		poll.v;
		if (!vulcanJob && partDetails?.layercount && partDetails?.globallayerthickness)
			return `${(Number(partDetails.layercount) * Number(partDetails.globallayerthickness)).toFixed(2)} mm`;
		return loadedHeight;
	});
	let currentLayers = $derived(Number(partDetails?.layercount ?? loadedLayers));
	let currentThickness = $derived(Number(partDetails?.globallayerthickness ?? String(loadedThickness).replace(' mm', '')));
	let heightCheck = $derived(buildHeightCheck(currentLayers, currentThickness, machineLimits));
	let currentEmptyLayer = $derived.by(() => {
		poll.v;
		const preview = walk(page.modules || []).find((module: any) => module.type === 'layerview');
		const layer = Number(preview?.platform?.currentlayer);
		return Number.isFinite(layer) && emptyLayers.includes(layer);
	});
	let nativeReport = $derived(calculateNativeReport(nativeGeometry || {
		emptyLayers: [],
		partVolumeMm3: null,
		supportVolumeMm3: null,
		scanSeconds: null,
		volumeBasis: ''
	}, nativeMaterial));
	let nativePowder = $derived(powderNecessity(currentLayers, currentThickness, machineLimits));
	let machineReady = $derived(converted3mf || buildSelected);
	let shownName = $derived(loadedName || vulcanJob?.summary?.filename || (buildSelected ? (partDetails?.name || '') : '') || 'No job loaded');
	let phase = $derived.by((): Phase => {
		if (view === 'report') return 'report';
		if (view === 'viewer') return 'viewer';
		if (view === 'convert') return 'convert';
		return 'start';
	});
	let convertReady = $derived(!!vulcanJob && !machineReady);
	let convertSourceName = $derived(loadedName || vulcanJob?.summary?.filename || 'this job');
	let convertSourceFormat = $derived.by(() => {
		const format = String(vulcanJob?.format || '').toLowerCase();
		if (format === 'htmjob' || format === 'mjob') return format;
		const name = convertSourceName.toLowerCase();
		if (name.endsWith('.htmjob')) return 'htmjob';
		if (name.endsWith('.mjob')) return 'mjob';
		return loadedKind === 'stl' ? 'mjob' : 'job';
	});
	let convertSourceLabel = $derived(
		convertSourceFormat === 'htmjob' ? 'HTMJOB' : convertSourceFormat === 'mjob' ? 'MJOB' : 'job'
	);
	let emptyLayerBadge = $derived.by(() => {
		if (!machineReady)
			return '';
		if (emptyLayers.length)
			return `Empty layers: ${formatLayerRanges(emptyLayers)}`;
		if (emptyLayerScan && emptyLayerScan !== 'No empty layers' && emptyLayerScan !== 'Checking layers…')
			return emptyLayerScan;
		return '';
	});
	let jobLoaded = $derived(!!loadedName || !!vulcanJob || buildSelected);
	let waiting = $derived(busy || !!progressLabel);

	function prepareOrigin () {
		return `${location.protocol}//${location.hostname}:8871`;
	}

	function walk (modules: any[], found: any[] = []) {
		for (const module of modules || []) {
			found.push(module);
			if (module.modules) walk(module.modules, found);
			if (module.sections) walk(module.sections, found);
			if (module.tabs) {
				for (const child of module.tabs)
					walk(child.modules || child.sections || [child], found);
			}
		}
		return found;
	}

	function allButtons () {
		const fromPage = walk(page.modules || []).flatMap((module: any) => module.buttons || []);
		const fromMap = app?.AppContent?.ModuleMap
			? [...app.AppContent.ModuleMap.values()].flatMap((module: any) => module.buttons || [])
			: [];
		return [...fromPage, ...fromMap];
	}

	function findBuildUpload () {
		return walk(page.modules || []).find((module: any) => module.type === 'upload' && (module.uploadclass === 'build' || !module.uploadclass));
	}

	function findRunButton () {
		return allButtons().find((btn: any) => btn.event === 'onopenrundialog' || btn.caption === 'Run');
	}

	function findCloseButton () {
		return allButtons().find((btn: any) => btn.event === 'closebuild' || btn.caption === 'Close Build');
	}

	function importErrorMessage (error: any) {
		reportPrepareError(error);
		return prepareStatus.detail || prepareStatus.message;
	}

	function stem (name: string) {
		return name.replace(/\.[^.]+$/, '') || 'build';
	}

	function safe3mfName (name: string) {
		const cleaned = name.replace(/[<>:"/\\|?*]+/g, '_').trim() || 'build';
		return cleaned.toLowerCase().endsWith('.3mf') ? cleaned : `${cleaned}.3mf`;
	}

	function namesMatch (left: string, right: string) {
		if (!left || !right) return false;
		return left === right || stem(left).toLowerCase() === stem(right).toLowerCase();
	}

	function setProgress (percent: number, label: string, detail = '') {
		progressPct = Math.max(0, Math.min(100, Math.round(percent)));
		progressLabel = label;
		progressDetail = detail;
	}

	function clearProgress () {
		progressPct = 0;
		progressLabel = '';
		progressDetail = '';
	}

	function parseProgress (value: any, fallbackLabel: string) {
		if (value == null || value === '')
			return { percent: progressPct || 0, label: fallbackLabel, detail: '' };
		if (typeof value === 'number')
			return { percent: value, label: fallbackLabel, detail: '' };
		if (typeof value === 'string') {
			const match = value.match(/(\d+)\s*(?:of|\/)\s*(\d+)/i);
			if (match) {
				const current = Number(match[1]);
				const total = Number(match[2]);
				return {
					percent: total > 0 ? (current * 100) / total : 0,
					label: fallbackLabel,
					detail: value
				};
			}
			return { percent: progressPct, label: fallbackLabel, detail: value };
		}
		if (typeof value === 'object') {
			const current = Number(value.current ?? value.percent ?? 0);
			const total = Number(value.total ?? 0);
			const percent = total > 0 ? (current * 100) / total : (Number.isFinite(current) ? current : 0);
			return {
				percent,
				label: fallbackLabel,
				detail: String(value.stage || value.detail || value.message || '')
			};
		}
		return { percent: 0, label: fallbackLabel, detail: String(value) };
	}

	async function sessionToken () {
		const response = await fetch(prepareOrigin() + '/session');
		const value = await response.json();
		if (!response.ok || !value.token)
			throw Error(value.error || 'Slicer, support and import tool is not ready');
		return value.token as string;
	}

	async function prepareGet (path: string, token?: string) {
		const auth = token || await sessionToken();
		const response = await fetch(prepareOrigin() + path, {
			headers: { Authorization: 'Bearer ' + auth }
		});
		const value = await response.json();
		if (!response.ok)
			throw Error(value.error || 'Slicer, support and import tool request failed');
		return value;
	}

	function eventSender () {
		const start = allButtons().find((btn: any) => btn.event === 'onstartpreparetool' && btn.uuid);
		if (start?.uuid) return start.uuid;
		const group = walk(page.modules || []).find((module: any) => module.name === 'preparetoolactions' || module.type === 'buttongroup');
		const nested = (group?.buttons || []).find((btn: any) => btn.event === 'onstartpreparetool' && btn.uuid);
		if (nested?.uuid) return nested.uuid;
		const run = findRunButton();
		if (run?.uuid) return run.uuid;
		const close = findCloseButton();
		if (close?.uuid) return close.uuid;
		throw Error('The slicer start control is not available on the Build page.');
	}

	async function waitForPrepareTool (timeoutMs = 15000) {
		const started = Date.now();
		while (Date.now() - started < timeoutMs) {
			try {
				await sessionToken();
				await requestPrepareStatusRefresh();
				return true;
			} catch {
				await new Promise((resolve) => setTimeout(resolve, 400));
			}
		}
		return false;
	}

	async function openPrepareTool () {
		startingTool = true;
		statusText = 'Opening slicer, support and import tool…';
		try {
			try {
				await connectPrepare();
				statusText = 'Slicer, support and import tool ready';
				return;
			} catch { /* start the helper, then reconnect */ }
			await app?.triggerUIEvent('onstartpreparetool', eventSender(), {});
			const ready = await waitForPrepareTool(20000);
			if (!ready)
				throw Error('Slicer, support and import tool did not start.');
			await connectPrepare();
			statusText = 'Slicer, support and import tool ready';
		} catch (error: any) {
			prepareError = error?.message || 'Slicer, support and import tool is not running';
			statusText = prepareError;
		} finally {
			startingTool = false;
		}
	}

	async function connectPrepare () {
		try {
			const token = await sessionToken();
			frameSrc = `${prepareOrigin()}/prepare.html?v=19#${token}`;
			reportSrc = `${prepareOrigin()}/prepare.html?v=19&view=report#${token}`;
			prepareError = '';
			try {
				const items = await prepareGet('/api/process-library', token);
				if (Array.isArray(items)) {
					presets = items.filter((item: any) => !item.unavailable);
					if (!presetId && presets[0]) presetId = presets[0].id;
				}
			} catch { /* material sets are only needed for SLC/CLI import */ }
			return token;
		} catch (error: any) {
			frameSrc = '';
			reportSrc = '';
			prepareError = error?.message || 'Slicer, support and import tool is not running';
			statusText = prepareError;
			throw error;
		}
	}

	async function upload3mf (file: File) {
		const upload = findBuildUpload();
		if (!upload)
			throw Error('The 3MF upload control is missing from the Build page.');
		setProgress(0, 'Uploading 3MF', file.name);
		const state = new AMCUploadState(upload.uuid);
		state.setChosenFile(file);
		await new Promise<void>((resolve, reject) => {
			state._onComplete = () => resolve();
			state._onError = () => reject(Error('3MF upload failed.'));
			app.performJobUpload(state, upload.uploadsuccessevent || 'onuploadfinished', upload.uploadfailureevent || '');
		});
		setProgress(88, 'Loading 3MF on the machine', file.name);
	}

	async function downloadGenerated3mf (token: string, name: string) {
		const response = await fetch(prepareOrigin() + '/api/generated-3mf', {
			headers: { Authorization: 'Bearer ' + token }
		});
		if (!response.ok)
			throw Error('Could not download the generated 3MF.');
		const blob = await response.blob();
		return new File([blob], name, { type: 'application/3mf' });
	}

	function applyJobSummary (job: any, name: string, kind: string) {
		vulcanJob = job;
		loadedName = name;
		loadedKind = kind;
		loadedLayers = job?.summary?.layer_count != null ? String(job.summary.layer_count) : '—';
		loadedThickness = job?.summary?.layer_height_mm != null ? `${job.summary.layer_height_mm} mm` : '—';
		const height = Number(job?.summary?.layer_count) * Number(job?.summary?.layer_height_mm);
		loadedHeight = Number.isFinite(height) ? `${height.toFixed(2)} mm` : '—';
		converted3mf = false;
		reportLoading = false;
		reportPct = 0;
	}

	function exchangeKind (name: string) {
		if (/\.slc$/i.test(name)) return 'slc';
		if (/\.cli\+?$/i.test(name)) return 'cli';
		return '';
	}

	async function selectedPreset (token: string) {
		if (!presetId)
			throw Error('Choose a saved material set before importing this file.');
		const value = await prepareGet('/api/process-preset?id=' + encodeURIComponent(presetId), token);
		if (!value?.preset)
			throw Error('Could not load the selected material set.');
		return value.preset;
	}

	async function pollPrepareProgress (token: string, mode: 'import' | 'prepare' | 'convert', epoch: number) {
		if (epoch !== progressEpoch) return;
		try {
			if (mode === 'convert') {
				const value = await prepareGet('/api/convert-progress', token);
				if (epoch !== progressEpoch) return;
				setProgress(value.percent || 0, value.detail || 'Converting to 3MF', value.detail || '');
				return;
			}
			if (mode === 'prepare') {
				const slice = await prepareGet('/api/slice', token);
				if (epoch !== progressEpoch) return;
				if (slice?.status && slice.status !== 'idle') {
					const parsed = parseProgress(
						slice.progress != null ? { current: slice.progress, total: 100, stage: slice.detail } : slice.detail,
						slice.detail || 'Slicer, support and import tool'
					);
					setProgress(parsed.percent, parsed.label, parsed.detail);
				}
				return;
			}
			const state = await prepareGet('/api/state', token);
			if (epoch !== progressEpoch) return;
			if (state?.file_loading) {
				const parsed = parseProgress(state.file_progress, 'Reading job file');
				setProgress(parsed.percent, parsed.label, parsed.detail);
			}
		} catch { /* keep the last visible progress */ }
	}

	function startProgressPoll (mode: 'import' | 'prepare' | 'convert', token: string) {
		stopProgressPoll();
		const epoch = progressEpoch;
		void pollPrepareProgress(token, mode, epoch);
		progressTimer = setInterval(() => { void pollPrepareProgress(token, mode, epoch); }, 250);
	}

	function stopProgressPoll () {
		progressEpoch += 1;
		if (progressTimer) {
			clearInterval(progressTimer);
			progressTimer = null;
		}
	}

	async function importExchange (file: File, token: string) {
		const headers: Record<string, string> = {
			Authorization: 'Bearer ' + token,
			'X-Filename': encodeURIComponent(file.name),
			'X-Request-ID': crypto.randomUUID()
		};
		const kind = exchangeKind(file.name);
		if (kind === 'slc') {
			const preset = await selectedPreset(token);
			headers['X-SLC-Options'] = encodeURIComponent(JSON.stringify({
				mode: 'contours',
				preset,
				z_origin: 'first_plane',
				xy_offset_mm: [0, 0]
			}));
		} else if (kind === 'cli') {
			if (cliMode === 'parameters') {
				headers['X-CLI-Options'] = encodeURIComponent(JSON.stringify({
					power_units: cliUnits,
					speed_units: 'mm/s'
				}));
			} else {
				const preset = await selectedPreset(token);
				headers['X-CLI-Options'] = encodeURIComponent(JSON.stringify({ mode: cliMode, preset }));
			}
		}
		startProgressPoll('import', token);
		const response = await fetch(prepareOrigin() + '/api/upload', { method: 'POST', headers, body: file });
		const job = await response.json();
		if (!response.ok)
			throw Error(job.error || 'Job import failed');
		const returnedName = job?.summary?.filename || '';
		if (returnedName && returnedName !== file.name)
			throw Error('JOB_IMPORT_NAME_MISMATCH');
		return job;
	}

	async function convertNamed (token: string, name: string) {
		startProgressPoll('convert', token);
		const response = await fetch(prepareOrigin() + '/api/convert-3mf', {
			method: 'POST',
			headers: {
				Authorization: 'Bearer ' + token,
				'Content-Type': 'application/json'
			},
			body: JSON.stringify({ job_id: vulcanJob?.id, name })
		});
		const value = await response.json();
		if (!response.ok)
			throw Error(value.error || '3MF conversion failed');
		return value;
	}

	function requestFilename (suggested: string) {
		filenameDraft = stem(suggested);
		view = 'convert';
		statusText = 'Name the 3MF file.';
	}

	function cancelConvert () {
		view = loadedKind === 'stl' ? 'prepare' : 'library';
		statusText = loadedKind === 'stl'
			? `${loadedName || 'Prepared job'} sliced. Convert to 3MF.`
			: 'Import a job file, an STL or SLC, or a 3MF.';
	}

	async function closeCurrentBuild () {
		if (!buildSelected && !converted3mf) return;
		const close = findCloseButton();
		if (!close?.event) return;
		app.triggerUIEvent(close.event, close.uuid, {});
		for (let i = 0; i < 20; i++) {
			await new Promise((resolve) => setTimeout(resolve, 150));
			if (!partDetails)
				break;
		}
	}

	async function confirmFilename () {
		const name = safe3mfName(filenameDraft);
		busy = true;
		clearPrepareError();
		setProgress(2, 'Converting to 3MF', name);
		statusText = `Converting to ${name}…`;
		try {
			const token = await sessionToken();
			const converted = await convertNamed(token, name);
			const file = await downloadGenerated3mf(token, converted.name || name);
			await upload3mf(file);
			loadedName = converted.name || name;
			converted3mf = true;
			prepareSession = false;
			await waitForBuildDetails();
			view = 'viewer';
			statusText = `${loadedName} is on the machine. Inspect the 3MF, then open the print report or run.`;
		} catch (error: any) {
			statusText = importErrorMessage(error);
			view = 'convert';
		} finally {
			stopProgressPoll();
			clearProgress();
			busy = false;
		}
	}

	async function waitForBuildDetails () {
		for (let i = 0; i < 40; i++) {
			if (partDetails?.layercount)
				return partDetails;
			await new Promise((resolve) => setTimeout(resolve, 250));
		}
		return partDetails;
	}

	function currentBuildUUID () {
		const preview = walk(page.modules || []).find((module: any) => module.type === 'layerview');
		const partlist = walk(page.modules || []).find((module: any) => module.type === 'partlist');
		return preview?.platform?.builduuid || partlist?.builduuid || '';
	}

	async function scanBuildLayers (builduuid: string, thickness: number, collectGeometry: boolean, onProgress?: (done: number, total: number) => void) {
		const layerCount = Number(partDetails?.layercount || 0);
		const empty: number[] = [];
		const totals = { partArea: 0, supportArea: 0, scanSeconds: 0, hasLoops: false };
		const workers = 6;
		let next = 0;
		let done = 0;
		async function worker () {
			while (next < layerCount) {
				const layerindex = next++;
				try {
					const layerJSON = await app.axiosPostRequest('/build/toolpath', { builduuid, layerindex });
					const segments = layerJSON?.data?.segments;
					if (layerIsEmpty(segments))
						empty.push(layerindex);
					else if (collectGeometry)
						accumulateLayerGeometry(segments, thickness, totals);
				} catch {
					empty.push(layerindex);
				}
				done += 1;
				onProgress?.(done, layerCount);
			}
		}
		await Promise.all(Array.from({ length: Math.min(workers, Math.max(layerCount, 1)) }, () => worker()));
		empty.sort((a, b) => a - b);
		return { empty, geometry: finishLayerGeometry(empty, thickness, totals) };
	}

	async function refreshEmptyLayers () {
		const builduuid = currentBuildUUID();
		const layerCount = Number(partDetails?.layercount || 0);
		if (!builduuid || !layerCount) {
			emptyLayers = [];
			emptyLayerScan = '';
			scannedBuild = '';
			return;
		}
		if (scannedBuild === builduuid && emptyLayerScan)
			return;
		scannedBuild = builduuid;
		emptyLayerScan = 'Checking layers…';
		const token = ++nativeScanToken;
		try {
			const result = await scanBuildLayers(builduuid, Number(partDetails?.globallayerthickness) || 0, false);
			if (token !== nativeScanToken) return;
			emptyLayers = result.empty;
			emptyLayerScan = result.empty.length
				? `Empty layers: ${formatLayerRanges(result.empty)}`
				: 'No empty layers';
		} catch {
			if (token !== nativeScanToken) return;
			emptyLayerScan = 'Could not check for empty layers.';
		}
	}

	async function loadNativeReport () {
		nativeMaterial = nativeMaterial || matchMaterial(shownName);
		const builduuid = currentBuildUUID();
		const thickness = Number(partDetails?.globallayerthickness);
		if (!builduuid || !Number.isFinite(thickness) || thickness <= 0) {
			nativeReportStatus = 'Load a 3MF to calculate material, weight and cost.';
			nativeGeometry = null;
			return;
		}
		nativeReportStatus = 'Calculating geometry and print time from the 3MF…';
		reportLoading = true;
		reportPct = 0;
		const token = ++nativeScanToken;
		try {
			const result = await scanBuildLayers(builduuid, thickness, true, (done, total) => {
				if (token !== nativeScanToken) return;
				reportPct = total > 0 ? Math.round((done * 100) / total) : 0;
			});
			if (token !== nativeScanToken) return;
			emptyLayers = result.empty;
			emptyLayerScan = result.empty.length
				? `Empty layers: ${formatLayerRanges(result.empty)}`
				: 'No empty layers';
			scannedBuild = builduuid;
			nativeGeometry = result.geometry;
			nativeReportStatus = `${partDetails?.layercount ?? loadedLayers} layers · ${formatAmount(thickness * 1000)} µm per layer`;
			reportPct = 100;
		} catch (error: any) {
			if (token !== nativeScanToken) return;
			nativeGeometry = null;
			nativeReportStatus = error?.message || 'Could not calculate this 3MF report.';
		} finally {
			if (token === nativeScanToken)
				reportLoading = false;
		}
	}

	function updateNativePowder () {
		const layers = Number(partDetails?.layercount ?? loadedLayers);
		const thickness = Number(partDetails?.globallayerthickness);
		if (!Number.isFinite(layers) || !Number.isFinite(thickness) || thickness <= 0) {
			powderNeed = '—';
			powderWarn = '';
			return;
		}
		const needed = (machineLimits.marginMm + thickness) * layers;
		powderNeed = `${needed.toFixed(2)} mm`;
		powderWarn = '';
	}

	async function restoreMatchingVulcanJob (name: string) {
		try {
			const token = await sessionToken();
			const state = await prepareGet('/api/state', token);
			const job = state?.job;
			if (job && namesMatch(job?.summary?.filename || '', name)) {
				vulcanJob = job;
				return job;
			}
		} catch { /* native 3MF report can still show layers and powder */ }
		return null;
	}

	async function finishExchange (file: File) {
		const token = await connectPrepare();
		const previousName = loadedName;
		const previousJob = vulcanJob;
		const previousKind = loadedKind;
		expectedJobName = file.name;
		loadedName = file.name;
		await closeCurrentBuild();
		try {
			const job = await importExchange(file, token);
			applyJobSummary(job, file.name, 'job');
			pendingExchange = null;
			requestFilename(file.name);
			statusText = `${file.name} imported. Name the 3MF file.`;
		} catch (error) {
			loadedName = previousName;
			vulcanJob = previousJob;
			loadedKind = previousKind;
			expectedJobName = previousJob?.summary?.filename || previousName;
			throw error;
		}
	}

	async function onFileChosen (file: File | null) {
		if (!file) return;
		selectedFile = file;
		selectedName = file.name;
		busy = true;
		clearPrepareError();
		setProgress(0, `Reading ${file.name}`, file.name);
		statusText = `Reading ${file.name}…`;
		try {
			if (/\.3mf$/i.test(file.name)) {
				await closeCurrentBuild();
				await upload3mf(file);
				vulcanJob = await restoreMatchingVulcanJob(file.name);
				loadedName = file.name;
				loadedKind = '3mf';
				converted3mf = true;
				prepareSession = false;
				await waitForBuildDetails();
				loadedLayers = partDetails?.layercount != null ? String(partDetails.layercount) : '—';
				loadedThickness = partDetails?.globallayerthickness ? `${partDetails.globallayerthickness} mm` : '—';
				const height = Number(partDetails?.layercount) * Number(partDetails?.globallayerthickness);
				loadedHeight = Number.isFinite(height) ? `${height.toFixed(2)} mm` : '—';
				updateNativePowder();
				view = 'viewer';
				statusText = `${file.name} loaded. Inspect the 3MF, then open the print report or run.`;
			} else if (exchangeKind(file.name)) {
				await connectPrepare();
				pendingExchange = file;
				statusText = `${file.name} selected. Confirm the import settings.`;
			} else {
				await finishExchange(file);
			}
		} catch (error: any) {
			statusText = importErrorMessage(error);
		} finally {
			stopProgressPoll();
			clearProgress();
			busy = false;
			if (fileInput) fileInput.value = '';
			if (threeMfInput) threeMfInput.value = '';
		}
	}

	async function confirmExchange () {
		if (!pendingExchange) return;
		busy = true;
		clearPrepareError();
		setProgress(0, `Reading ${pendingExchange.name}`, pendingExchange.name);
		statusText = `Reading ${pendingExchange.name}…`;
		try {
			await finishExchange(pendingExchange);
		} catch (error: any) {
			statusText = importErrorMessage(error);
		} finally {
			stopProgressPoll();
			clearProgress();
			busy = false;
		}
	}

	async function openPrepare () {
		prepareSession = true;
		view = 'prepare';
		clearPrepareError();
		statusText = convertReady
			? `${loadedName} sliced. Convert to 3MF.`
			: 'Import an STL or SLC model.';
		if (!frameSrc) {
			try { await connectPrepare(); }
			catch { /* error text is shown in the prepare host */ }
		}
		try {
			const token = await sessionToken();
			startProgressPoll('prepare', token);
		} catch { /* prepare host already shows the connection error */ }
	}

	function acceptPreparedJob (job: any) {
		const name = job?.summary?.filename || '';
		if (expectedJobName && name && name !== expectedJobName && view !== 'prepare')
			return false;
		if (busy && loadedKind === 'job' && loadedName && name && name !== loadedName)
			return false;
		return true;
	}

	async function onPrepareMessage (event: MessageEvent) {
		if (!event.data) return;
		if (event.data.type === 'mastrex-job-ready') {
			if (machineReady)
				return;
			if (!acceptPreparedJob(event.data.job))
				return;
			const preparedName = event.data.job?.summary?.filename || 'prepared job';
			const importedJob = loadedKind === 'job';
			applyJobSummary(event.data.job, preparedName, importedJob ? 'job' : (view === 'prepare' || prepareSession ? 'stl' : (loadedKind || 'job')));
			if (!importedJob)
				prepareSession = true;
			expectedJobName = preparedName;
			stopProgressPoll();
			clearProgress();
			clearPrepareError();
			if (view !== 'prepare' && view !== 'convert')
				view = 'library';
			statusText = importedJob
				? `${loadedName} imported. Name the 3MF file.`
				: `${loadedName} sliced. Convert to 3MF.`;
			return;
		}
		if (event.data.type === 'mastrex-open-convert') {
			if (!acceptPreparedJob(event.data.job) && event.data.job)
				return;
			if (event.data.job)
				applyJobSummary(event.data.job, event.data.job?.summary?.filename || loadedName || 'prepared job', loadedKind || 'stl');
			requestFilename(loadedName || event.data.job?.summary?.filename || 'build');
			return;
		}
		if (event.data.type === 'mastrex-report-calculated') {
			reportLoading = false;
			reportPct = 100;
			return;
		}
		if (event.data.type === 'mastrex-report-ready' && vulcanJob) {
			const frame = document.querySelector('iframe[title="Print report"]') as HTMLIFrameElement | null;
			frame?.contentWindow?.postMessage({ type: 'mastrex-open-report', job: vulcanJob }, prepareOrigin());
			void collectPowder();
			return;
		}
		if (event.data.type === 'mastrex-3mf-ready') {
			busy = true;
			setProgress(70, 'Loading generated 3MF', event.data.name || '');
			try {
				const token = await sessionToken();
				const file = await downloadGenerated3mf(token, event.data.name || 'build.3mf');
				await upload3mf(file);
				loadedName = event.data.name || file.name;
				converted3mf = true;
				prepareSession = false;
				view = 'viewer';
				statusText = `${loadedName} is on the machine. Inspect the 3MF, then open the print report or run.`;
			} catch (error: any) {
				statusText = error?.message || 'Could not load the generated 3MF.';
			} finally {
				clearProgress();
				busy = false;
			}
		}
	}

	function readParam (entries: any[], name: string) {
		const row = (entries || []).find((entry: any) => entry.paramName === name);
		const value = Number(row?.paramValue);
		return Number.isFinite(value) ? value : null;
	}

	async function collectPowder () {
		const powder: Record<string, number | boolean | null> = {
			marginMm: 0.03, poslimitMm: 107, neglimitMm: -3, positionMm: null, live: false,
			m3PoslimitMm: 113, m3NeglimitMm: -3, m3PositionMm: null, m3Live: false
		};
		const modules = app?.AppContent?.ModuleMap ? [...app.AppContent.ModuleMap.values()] : [];
		for (const module of modules) {
			if (module?.type !== 'parameterlist' || !module.uuid) continue;
			try {
				const result = await app.axiosGetRequest('/frontend/parameterlist/' + module.uuid);
				const definitions = Array.isArray(result?.data?.entries) ? result.data.entries : [];
				const values = Array.isArray(result?.data?.values) ? result.data.values : [];
				const entries = definitions.map((definition: any, index: number) => ({
					...definition,
					paramValue: index < values.length ? values[index] : definition.paramValue
				}));
				const margin = readParam(entries, 'm2_supplymargin');
				const poslimit = readParam(entries, 'm2_poslimit');
				const neglimit = readParam(entries, 'm2_neglimit');
				const position = readParam(entries, 'm2_position');
				const m3Poslimit = readParam(entries, 'm3_poslimit');
				const m3Neglimit = readParam(entries, 'm3_neglimit');
				const m3Position = readParam(entries, 'm3_position');
				if (margin !== null) powder.marginMm = margin;
				if (poslimit !== null) powder.poslimitMm = poslimit;
				if (neglimit !== null) powder.neglimitMm = neglimit;
				if (position !== null) powder.positionMm = position;
				if (poslimit !== null && neglimit !== null && poslimit > 0 && poslimit > neglimit)
					powder.live = true;
				if (m3Poslimit !== null) powder.m3PoslimitMm = m3Poslimit;
				if (m3Neglimit !== null) powder.m3NeglimitMm = m3Neglimit;
				if (m3Position !== null) powder.m3PositionMm = m3Position;
				if (m3Poslimit !== null && m3Neglimit !== null && m3Poslimit > 0 && m3Poslimit > m3Neglimit)
					powder.m3Live = true;
			} catch { /* not every list has M2 or M3 values */ }
		}
		machineLimits = {
			marginMm: Number(powder.marginMm),
			poslimitMm: Number(powder.poslimitMm),
			neglimitMm: Number(powder.neglimitMm),
			positionMm: powder.positionMm === null ? null : Number(powder.positionMm),
			live: !!powder.live,
			m3PoslimitMm: Number(powder.m3PoslimitMm),
			m3NeglimitMm: Number(powder.m3NeglimitMm),
			m3PositionMm: powder.m3PositionMm === null ? null : Number(powder.m3PositionMm),
			m3Live: !!powder.m3Live
		};
		prepareFrame?.contentWindow?.postMessage({ type: 'mastrex-powder', powder }, prepareOrigin());
		const reportFrame = document.querySelector('iframe[title="Print report"]') as HTMLIFrameElement | null;
		reportFrame?.contentWindow?.postMessage({ type: 'mastrex-powder', powder }, prepareOrigin());
		const layers = Number(partDetails?.layercount ?? loadedLayers);
		const thickness = Number(partDetails?.globallayerthickness);
		if (Number.isFinite(layers) && Number.isFinite(thickness) && thickness > 0) {
			const check = powderNecessity(layers, thickness, machineLimits);
			powderNeed = check.needed !== null ? `${check.needed.toFixed(2)} mm` : '—';
			powderWarn = check.short
				? `Machine powder ${check.available.toFixed(2)} mm is lower than the ${Number(check.needed).toFixed(2)} mm necessity.`
				: '';
		}
		return powder;
	}

	async function openReport () {
		if (!vulcanJob && loadedName)
			vulcanJob = await restoreMatchingVulcanJob(loadedName);
		if (!vulcanJob && !machineReady) {
			statusText = 'Import or prepare a job before opening the print report.';
			return;
		}
		view = 'report';
		reportLoading = true;
		reportPct = 0;
		statusText = shownName ? `Print report · ${shownName}` : 'Print report';
		void collectPowder();
		if (!vulcanJob)
			void loadNativeReport();
	}

	function skipReportToRun () {
		reportLoading = false;
		runBuild();
	}

	function openViewer () {
		view = 'viewer';
		statusText = machineReady
			? (shownName ? `3MF viewer · ${shownName}` : '3MF viewer')
			: 'Select a 3MF in the viewer.';
	}

	function runBuild () {
		if (!machineReady) {
			statusText = 'Convert this job to 3MF before running.';
			return;
		}
		const run = findRunButton();
		if (!run?.event) {
			statusText = 'The Run control is not available for this build.';
			return;
		}
		app.triggerUIEvent(run.event, run.uuid, {});
	}

	function goStep (step: Phase) {
		if (step === 'start') {
			if (prepareSession && loadedKind !== 'job' && !machineReady) {
				void openPrepare();
				return;
			}
			view = 'library';
			statusText = machineReady
				? `${shownName} is loaded. Open the 3MF viewer.`
				: convertReady
					? `${loadedName} sliced. Convert to 3MF.`
					: 'Import a job file, an STL or SLC, or a 3MF.';
			return;
		}
		if (step === 'convert' && convertReady) {
			requestFilename(loadedName);
			return;
		}
		if (step === 'viewer') {
			openViewer();
			return;
		}
		if (step === 'report')
			void openReport();
	}

	function clearLocalJob () {
		vulcanJob = null;
		loadedName = '';
		loadedKind = '';
		loadedLayers = loadedThickness = 		loadedHeight = '—';
		converted3mf = false;
		prepareSession = false;
		emptyLayers = [];
		emptyLayerScan = '';
		scannedBuild = '';
		nativeGeometry = null;
		nativeReportStatus = '';
		pendingExchange = null;
		selectedName = '';
		selectedFile = null;
		expectedJobName = '';
		reportLoading = false;
		reportPct = 0;
		view = 'library';
		statusText = 'Import a job file, an STL or SLC, or a 3MF.';
		clearPrepareError();
	}

	async function removeJob () {
		busy = true;
		try {
			if (buildSelected || converted3mf) {
				const close = findCloseButton();
				if (!close?.event) {
					statusText = 'Could not find the Close Build control.';
					return;
				}
				app.triggerUIEvent(close.event, close.uuid, {});
				for (let i = 0; i < 20; i++) {
					await new Promise((resolve) => setTimeout(resolve, 150));
					if (!partDetails)
						break;
				}
				if (partDetails) {
					statusText = 'The machine still has this build loaded.';
					return;
				}
			}
			clearLocalJob();
		} finally {
			busy = false;
		}
	}

	function consumeIntent () {
		let intent = '';
		try {
			intent = sessionStorage.getItem('mastrex.buildIntent') || '';
			sessionStorage.removeItem('mastrex.buildIntent');
		} catch { /* ignore */ }
		if (intent === 'prepare') {
			void openPrepare();
			return;
		}
		if (intent === 'viewer')
			openViewer();
	}

	$effect(() => {
		poll.v;
		if (!openedExistingBuild && view === 'library' && buildSelected) {
			openedExistingBuild = true;
			openViewer();
		}
	});

	$effect(() => {
		poll.v;
		if (view !== 'viewer' || !partDetails?.name)
			return;
		loadedName = partDetails.name;
		loadedKind = loadedKind || '3mf';
		converted3mf = true;
		loadedLayers = partDetails.layercount != null ? String(partDetails.layercount) : loadedLayers;
		loadedThickness = partDetails.globallayerthickness ? `${partDetails.globallayerthickness} mm` : loadedThickness;
		const height = Number(partDetails.layercount) * Number(partDetails.globallayerthickness);
		if (Number.isFinite(height))
			loadedHeight = `${height.toFixed(2)} mm`;
		void refreshEmptyLayers();
	});

	onMount(() => {
		void connectPrepare().catch(() => {});
		void collectPowder();
		window.addEventListener('message', onPrepareMessage);
		powderTimer = setInterval(() => { void collectPowder(); }, 2000);
		consumeIntent();
	});

	onDestroy(() => {
		window.removeEventListener('message', onPrepareMessage);
		if (powderTimer) clearInterval(powderTimer);
		stopProgressPoll();
	});
</script>

<div class="build-shell">
	<header class="sequence-bar">
		<ol class="steps">
			<li class:active={phase === 'start'} class:done={phase !== 'start'}>
				<button type="button" onclick={() => goStep('start')}>1 Start</button>
			</li>
			<li class:active={phase === 'convert'} class:done={machineReady}>
				<button type="button" onclick={() => goStep('convert')} disabled={!convertReady}>2 Convert</button>
			</li>
			<li class:active={phase === 'viewer'} class:done={phase === 'report'}>
				<button type="button" onclick={() => goStep('viewer')} disabled={!machineReady}>3 Viewer</button>
			</li>
			<li class:active={phase === 'report'}>
				<button type="button" onclick={() => goStep('report')} disabled={!machineReady}>4 Report</button>
			</li>
		</ol>
		<div class="sequence-job">
			<strong>{shownName}</strong>
			{#if emptyLayerBadge}
				<span class="layer-badge" class:warn={emptyLayers.length > 0} title={emptyLayerBadge}>{emptyLayerBadge}</span>
			{/if}
			{#if heightCheck.possible === false}
				<span class="layer-badge warn">M3 travel {formatAmount(heightCheck.travel)} mm</span>
			{/if}
			<button class="remove" type="button" onclick={() => void removeJob()} disabled={!jobLoaded || busy}>Remove job</button>
		</div>
	</header>

	<section class="slicer-status" class:active={prepareStatus.active || waiting} class:offline={!prepareStatus.online} class:error={prepareStatus.error} aria-live="polite">
		<div>
			<span>Slicer, support and import tool</span>
			<strong>{prepareStatus.active || prepareStatus.error ? prepareStatus.message : (progressLabel || prepareStatus.message)}</strong>
			{#if prepareStatus.error && prepareStatus.detail}
				<small>{prepareStatus.detail}</small>
			{/if}
		</div>
		{#if prepareStatus.active || waiting}
			<em>{prepareStatus.active ? prepareStatus.percent : progressPct}%</em>
			<div class="progress-track"><span style={`width:${prepareStatus.active ? prepareStatus.percent : progressPct}%`}></span></div>
		{:else if !prepareStatus.online}
			<button class="primary" type="button" onclick={() => void openPrepareTool()} disabled={startingTool}>
				{startingTool ? 'Opening…' : 'Open slicer, support and import tool'}
			</button>
		{/if}
	</section>

	{#if view === 'prepare' || (prepareSession && loadedKind !== 'job' && frameSrc)}
		<div class="prepare-host" hidden={view !== 'prepare'}>
			<div class="prepare-bar">
				<button onclick={() => { stopProgressPoll(); view = 'library'; }}>← Build</button>
				<span>1 Model · 2 Supports · 3 Process and slice</span>
				{#if convertReady}
					<button class="primary" onclick={() => requestFilename(loadedName)} disabled={busy}>Convert to 3MF</button>
				{/if}
			</div>
			{#if frameSrc}
				<iframe bind:this={prepareFrame} title="Prepare model" src={frameSrc} onload={() => { void collectPowder(); }}></iframe>
			{:else}
				<p class="prepare-error">{prepareError || statusText}</p>
				<button class="primary" onclick={() => void openPrepareTool()} disabled={startingTool}>
					{startingTool ? 'Opening…' : 'Open slicer, support and import tool'}
				</button>
			{/if}
		</div>
	{/if}
	{#if view === 'convert'}
		<div class="library-wrap">
			<section class="card convert-card">
				<span class="eyebrow">CONVERT</span>
				<h1>Name the 3MF file</h1>
				<p>Converting {convertSourceLabel} <strong>{convertSourceName}</strong>.</p>
				<p>{convertSourceFormat === 'htmjob'
					? 'This HTMJOB already contains the laser scan paths. Conversion writes those paths into the machine 3MF.'
					: convertSourceFormat === 'mjob'
						? 'This MJOB already contains the sliced laser scan paths. Conversion writes those paths into the machine 3MF.'
						: 'Conversion writes the prepared scan paths into the machine 3MF.'}</p>
				<p>This is the file the machine viewer will open.</p>
				<form class="convert-form" onsubmit={(event) => { event.preventDefault(); void confirmFilename(); }}>
					<input bind:value={filenameDraft} maxlength="80" disabled={busy} />
					<div class="actions">
						<button type="button" onclick={cancelConvert} disabled={busy}>Cancel</button>
						<button class="primary" type="submit" disabled={busy || !filenameDraft.trim()}>Convert to 3MF</button>
					</div>
				</form>
			</section>
		</div>
	{:else if view === 'report'}
		<div class="prepare-host">
			<div class="prepare-bar">
				<button onclick={() => { view = machineReady ? 'viewer' : 'library'; }}>← {machineReady ? 'Viewer' : 'Build'}</button>
				<span>Print report · {shownName}</span>
				{#if machineReady}
					<button class="primary" onclick={runBuild}>Run</button>
				{/if}
			</div>
			{#if reportLoading}
				<section class="report-wait">
					<strong>{reportPct}%</strong>
					<p>Calculating print report…</p>
					<div class="progress-track"><span style={`width:${reportPct}%`}></span></div>
					{#if machineReady}
						<button class="primary" type="button" onclick={skipReportToRun}>Skip to Run</button>
					{/if}
				</section>
			{/if}
			{#if vulcanJob && reportSrc}
				<iframe
					class:report-hidden={reportLoading}
					title="Print report"
					src={reportSrc}
					onload={(event) => {
						const frame = event.currentTarget as HTMLIFrameElement;
						frame.contentWindow?.postMessage({ type: 'mastrex-open-report', job: vulcanJob }, prepareOrigin());
						void collectPowder();
					}}
				></iframe>
			{:else if !reportLoading}
				<section class="shared-report">
					<div class="report-heading">
						<div>
							<h1>Print report</h1>
							<p>{shownName}</p>
						</div>
					</div>
					<p>{nativeReportStatus || 'Print estimates for the loaded 3MF: material, weight, cost, time, powder and build height.'}</p>
					<div class="report-results">
						<div><h2>Finished part weight</h2><strong>{nativeReport.weight !== null ? formatAmount(nativeReport.weight) + ' g' : (nativeGeometry?.partVolumeMm3 != null ? 'Confirm material' : 'Unavailable')}</strong><p>After support removal</p></div>
						<div><h2>Estimated print time</h2><strong>{formatDuration(nativeGeometry?.scanSeconds ?? null)}</strong><p>Scan travel from the 3MF toolpaths</p></div>
						<div><h2>Total print cost</h2><strong>{formatCost(nativeReport.totalPrintCost)}</strong><p>{nativeReport.totalPrintCost !== null ? 'Part and supports' : (nativeMaterial ? 'Part and support volumes required' : 'Confirm material')}</p></div>
					</div>
					<section class="report-block">
						<h2>Part and material</h2>
						<label class="report-material">Confirm material
							<select bind:value={nativeMaterial}>
								<option value="">Choose material…</option>
								{#each [...MATERIALS.keys()] as name}
									<option value={name}>{name}</option>
								{/each}
							</select>
						</label>
						<p>{nativeMaterial ? `Confirm this is the powder in the machine: ${nativeMaterial}.` : 'Confirm the material from the loaded laser settings.'}</p>
						<div class="report-values">
							<p><span>Nominal solid density</span><strong>{nativeReport.density !== null ? formatAmount(nativeReport.density) + ' g/cm³' : '—'}</strong></p>
							<p><span>Part volume</span><strong>{nativeGeometry?.partVolumeMm3 != null ? formatAmount(nativeGeometry.partVolumeMm3) + ' mm³' : 'Unavailable'}</strong></p>
							<p><span>Support volume</span><strong>{nativeGeometry?.supportVolumeMm3 != null ? formatAmount(nativeGeometry.supportVolumeMm3) + ' mm³' : 'Unavailable'}</strong></p>
							<p><span>Powder price</span><strong>{nativeReport.unitPrice !== null ? '$' + nativeReport.unitPrice + ' / lb' : 'Confirm material'}</strong></p>
							<p><span>Part powder cost</span><strong>{formatCost(nativeReport.partCost)}</strong></p>
							<p><span>Support powder cost</span><strong>{formatCost(nativeReport.supportCost)}</strong></p>
						</div>
						<p>{nativeGeometry?.volumeBasis || 'Closed 3MF contours multiplied by layer thickness.'}</p>
					</section>
					<section class="report-block">
						<h2>Layers and height</h2>
						<p>{partDetails?.layercount ?? loadedLayers} layers · {partDetails?.globallayerthickness ? partDetails.globallayerthickness + ' mm' : loadedThickness} · {displayHeight}</p>
						{#if emptyLayerScan}<p>{emptyLayerScan}</p>{/if}
					</section>
					<section class="report-block">
						<h2>Powder necessity</h2>
						<p>{nativePowder.needed !== null ? formatAmount(nativePowder.needed) + ' mm' : powderNeed}</p>
						<p>Powder necessity is (M2 supply margin + layer height) × layers. Default margin is 0.03 mm when the machine value is not available.</p>
						{#if nativePowder.short || nativePowder.exceedsTravel || powderWarn}<p class="warn">{powderWarn || `Machine powder ${formatAmount(nativePowder.available)} mm is lower than the ${formatAmount(nativePowder.needed)} mm necessity.`}</p>{/if}
					</section>
					<section class="report-block">
						<h2>Build height</h2>
						<p>{heightCheck.height !== null ? formatAmount(heightCheck.height) + ' mm' : displayHeight} · M3 travel {formatAmount(heightCheck.travel)} mm</p>
						<p>M3 limits {formatAmount(heightCheck.neglimitMm)} to {formatAmount(heightCheck.poslimitMm)} mm{machineLimits.m3Live && machineLimits.m3PoslimitMm > machineLimits.m3NeglimitMm ? ' · live machine values' : ' · machine defaults'}.</p>
						{#if heightCheck.possible === false}
							<p class="warn">Build height {formatAmount(heightCheck.height)} mm exceeds the M3 axis travel of {formatAmount(heightCheck.travel)} mm.</p>
						{:else if heightCheck.possible}
							<p>This build height fits within the M3 axis travel.</p>
						{/if}
					</section>
				</section>
			{/if}
		</div>
	{:else if view === 'viewer'}
		<div class="viewer-host">
			<div class="prepare-bar">
				<button onclick={() => { view = 'library'; }}>← Build</button>
				<span>{shownName ? `3MF viewer · ${shownName}` : '3MF viewer'}</span>
				{#if machineReady}
					<button onclick={() => void openReport()} disabled={busy}>Print report</button>
					<button class="primary" onclick={runBuild} disabled={busy}>Run</button>
				{/if}
			</div>
			{#if currentEmptyLayer}
				<div class="viewer-notes warn">
					<p>Layer {walk(page.modules || []).find((module: any) => module.type === 'layerview')?.platform?.currentlayer} is empty.</p>
				</div>
			{/if}
			<div class="viewer-body">
				{#each page.modules || [] as mod (mod.uuid)}
					<div class="viewer-module">
						<ModuleFactory module={mod} {app} />
					</div>
				{/each}
			</div>
		</div>
	{:else if view !== 'prepare'}
		<div class="library-wrap">
			<div class="library">
				<section class="card">
					<span class="eyebrow">START</span>
					<h1>Choose how to begin</h1>
					<div class="start-cards">
						<button class="start-card primary-card" type="button" onclick={() => fileInput?.click()} disabled={busy}>
							<span class="start-icon"><FileArchive size={28} /></span>
							<strong>Import a job file</strong>
							<small>HTMJOB · MJOB · CLI / CLI+</small>
						</button>
						<button class="start-card" type="button" onclick={() => void openPrepare()} disabled={busy}>
							<span class="start-icon"><Box size={28} /></span>
							<strong>Import STL/SLC</strong>
							<small>STL models and SLC slices</small>
						</button>
						<button class="start-card" type="button" onclick={() => threeMfInput?.click()} disabled={busy}>
							<span class="start-icon"><Layers size={28} /></span>
							<strong>I have a 3mf</strong>
							<small>Open a machine 3MF in the viewer</small>
						</button>
					</div>
					<div class="drop">
						<strong>Selected file</strong>
						<span>{selectedName || 'No file selected'}</span>
						<input
							bind:this={fileInput}
							type="file"
							accept=".htmjob,.mjob,.cli,.cli+"
							hidden
							onchange={(event) => onFileChosen((event.currentTarget as HTMLInputElement).files?.[0] || null)}
						/>
						<input
							bind:this={threeMfInput}
							type="file"
							accept=".3mf"
							hidden
							onchange={(event) => onFileChosen((event.currentTarget as HTMLInputElement).files?.[0] || null)}
						/>
					</div>
					{#if pendingExchange}
						<div class="import-options">
							{#if exchangeKind(pendingExchange.name) === 'cli'}
								<label>File contents
									<select bind:value={cliMode}>
										<option value="parameters">Toolpaths with POWER / SPEED</option>
										<option value="contours">Closed contours</option>
										<option value="paths">Existing hatch paths</option>
									</select>
								</label>
								{#if cliMode === 'parameters'}
									<label>Source power units
										<select bind:value={cliUnits}>
											<option value="vendor_source_units">Printer vendor units (0–500)</option>
										</select>
									</label>
								{/if}
							{/if}
							{#if exchangeKind(pendingExchange.name) === 'slc' || cliMode !== 'parameters'}
								<label>Material set
									<select bind:value={presetId}>
										{#each presets as item}
											<option value={item.id}>{item.name}{item.material ? ' · ' + item.material : ''}</option>
										{/each}
									</select>
								</label>
							{/if}
							<button class="primary" onclick={() => void confirmExchange()} disabled={busy}>Import file</button>
						</div>
					{/if}
				</section>

				<section class="card">
					<span class="eyebrow">CURRENT JOB</span>
					<h2>{shownName}</h2>
					<div class="stats">
						<article><span>Layers</span><strong>{vulcanJob ? loadedLayers : (partDetails?.layercount ?? loadedLayers)}</strong></article>
						<article><span>Thickness</span><strong>{vulcanJob ? loadedThickness : (partDetails?.globallayerthickness ? partDetails.globallayerthickness + ' mm' : loadedThickness)}</strong></article>
						<article><span>Build height</span><strong>{displayHeight}</strong></article>
						<article><span>Stage</span><strong>{machineReady ? '3MF ready' : vulcanJob ? 'Imported' : '—'}</strong></article>
						{#if heightCheck.possible === false}
							<article class="warn-card"><span>M3 travel</span><strong>{formatAmount(heightCheck.travel)} mm</strong></article>
						{/if}
					</div>
					<div class="actions">
						{#if convertReady}
							<button class="primary" onclick={() => requestFilename(loadedName)} disabled={busy}>2 Convert to 3MF</button>
						{:else if machineReady}
							<button class="primary" onclick={openViewer} disabled={busy}>3 Open 3MF viewer</button>
						{/if}
					</div>
				</section>
			</div>
		</div>
	{/if}
</div>

<style>
	.build-shell {
		height: 100%;
		min-height: 0;
		display: flex;
		flex-direction: column;
		gap: 10px;
	}
	.sequence-bar {
		display: flex;
		justify-content: space-between;
		gap: 12px;
		align-items: center;
	}
	.steps {
		display: flex;
		gap: 8px;
		list-style: none;
		margin: 0;
		padding: 0;
		flex: 1;
	}
	.steps li { flex: 1; }
	.steps button {
		width: 100%;
		background: #2a2a2a;
		color: #9a9a9a;
		border-radius: 12px;
		padding: 8px 10px;
		font-size: 12px;
	}
	.steps li.active button { color: #fff; background: #d83120; }
	.steps li.done button { color: #f2f2f2; background: #3a3a3a; }
	.steps button:disabled { opacity: 0.45; }
	.sequence-job {
		display: flex;
		align-items: center;
		gap: 10px;
		min-width: 0;
	}
	.sequence-job strong {
		max-width: 220px;
		overflow: hidden;
		text-overflow: ellipsis;
		white-space: nowrap;
		color: #f2f2f2;
		font-size: 13px;
	}
	.layer-badge {
		max-width: 220px;
		overflow: hidden;
		text-overflow: ellipsis;
		white-space: nowrap;
		color: #bdbdbd;
		font-size: 12px;
	}
	.layer-badge.warn { color: #f0c36a; }
	.remove {
		background: #5a2420;
		color: #ffd2cc;
		white-space: nowrap;
	}
	.slicer-status {
		display: grid;
		grid-template-columns: 1fr auto;
		gap: 8px 16px;
		background: #2a2a2a;
		border-radius: 16px;
		padding: 10px 16px;
		color: #f2f2f2;
	}
	.slicer-status span { display: block; color: #9a9a9a; font-size: 11px; letter-spacing: 0.08em; }
	.slicer-status strong { display: block; margin-top: 2px; font-size: 14px; }
	.slicer-status small { display: block; color: #bdbdbd; margin-top: 2px; }
	.slicer-status em { font-style: normal; font-size: 24px; font-weight: 700; }
	.slicer-status button { justify-self: end; }
	.slicer-status.active { background: #333; }
	.slicer-status.offline, .slicer-status.error { background: #4a1f1c; }
	.progress-track {
		grid-column: 1 / -1;
		height: 10px;
		border-radius: 999px;
		background: #1b1b1b;
		overflow: hidden;
	}
	.progress-track span {
		display: block;
		height: 100%;
		background: linear-gradient(90deg, #e23a2c, #f0a15a);
	}
	.library-wrap {
		flex: 1;
		min-height: 0;
		display: flex;
		flex-direction: column;
	}
	.library {
		flex: 1;
		min-height: 0;
		display: grid;
		grid-template-columns: 1.15fr 0.85fr;
		gap: 16px;
		padding: 0 4px 8px 0;
	}
	.card {
		background: #2a2a2a;
		border-radius: 22px;
		padding: 22px 22px 18px;
		display: flex;
		flex-direction: column;
		min-width: 0;
		min-height: 100%;
		color: #f2f2f2;
		overflow: auto;
	}
	.eyebrow { color: #9a9a9a; font-size: 11px; letter-spacing: 0.12em; }
	h1, h2 { margin: 8px 0; }
	.start-cards {
		display: grid;
		gap: 12px;
		margin: 8px 0 14px;
	}
	.start-card {
		width: 100%;
		min-height: 108px;
		padding: 18px 18px 16px;
		border-radius: 18px;
		background: #3b3b3b;
		display: flex;
		flex-direction: column;
		align-items: flex-start;
		justify-content: space-between;
		gap: 8px;
		text-align: left;
	}
	.start-card strong { font-size: 20px; font-weight: 600; }
	.start-card small { color: #cfcfcf; font-size: 13px; }
	.start-icon {
		width: 42px;
		height: 42px;
		border-radius: 12px;
		background: #2c2c2c;
		display: inline-flex;
		align-items: center;
		justify-content: center;
		color: #f2f2f2;
	}
	.start-card.primary-card {
		background: linear-gradient(165deg, #e23a2c, #c4271c);
	}
	.start-card.primary-card small { color: #ffd7d1; }
	.start-card.primary-card .start-icon { background: rgba(0, 0, 0, 0.18); color: #fff; }
	.start-card:disabled { opacity: 0.55; }
	.drop {
		border: 1px solid #3d3d3d;
		border-radius: 16px;
		padding: 16px;
		display: flex;
		flex-direction: column;
		align-items: flex-start;
		gap: 6px;
		background: #242424;
	}
	button {
		border: 0;
		border-radius: 10px;
		background: #3a3a3a;
		color: #fff;
		padding: 8px 14px;
	}
	.primary { background: #d83120; }
	.stats {
		display: grid;
		grid-template-columns: 1fr 1fr;
		gap: 10px;
		margin: 12px 0;
	}
	.stats article {
		background: #333;
		border-radius: 14px;
		padding: 12px;
		display: flex;
		flex-direction: column;
		gap: 8px;
	}
	.stats span { color: #aaa; font-size: 12px; }
	.actions { display: flex; gap: 10px; margin-top: auto; }
	.actions .primary { flex: 1; }
	.prepare-host[hidden] { display: none !important; }
	.prepare-host, .viewer-host {
		flex: 1;
		min-height: 0;
		display: flex;
		flex-direction: column;
		gap: 8px;
	}
	.prepare-bar {
		display: flex;
		align-items: center;
		gap: 10px;
		color: #ddd;
		font-size: 13px;
	}
	.prepare-error { color: #f2f2f2; }
	.report-hidden { display: none !important; }
	.prepare-host iframe, .viewer-body, .viewer-module {
		flex: 1;
		min-height: 0;
		width: 100%;
		border: 0;
		border-radius: 16px;
		background: #0c141c;
	}
	.viewer-body, .viewer-module { display: flex; flex-direction: column; }
	.shared-report {
		flex: 1;
		background: #2a2a2a;
		border-radius: 18px;
		padding: 28px;
		color: #f2f2f2;
		overflow: auto;
	}
	.shared-report h1 { margin: 0 0 6px; font-size: 28px; }
	.report-results {
		display: grid;
		grid-template-columns: repeat(3, minmax(0, 1fr));
		gap: 12px;
		margin: 18px 0;
	}
	.report-results div, .report-block {
		background: #333;
		border-radius: 14px;
		padding: 14px;
	}
	.report-results strong { display: block; margin-top: 8px; font-size: 22px; }
	.report-results h2, .report-block h2 { margin: 0; font-size: 13px; color: #bbb; }
	.shared-report .warn, .viewer-notes.warn { color: #f0c36a; }
	.viewer-notes {
		background: #2a2a2a;
		border-radius: 12px;
		padding: 10px 14px;
		color: #f2f2f2;
	}
	.viewer-notes p { margin: 0; }
	.viewer-host :global(button[title="Run"]) { display: none !important; }
	.report-material {
		display: grid;
		gap: 6px;
		margin: 10px 0;
		color: #ddd;
		font-size: 13px;
	}
	.report-material select {
		border: 0;
		border-radius: 10px;
		background: #3a3a3a;
		color: #fff;
		padding: 8px 10px;
	}
	.report-values {
		display: grid;
		grid-template-columns: 1fr 1fr;
		gap: 8px 16px;
		margin: 12px 0;
	}
	.report-values p { margin: 0; display: flex; justify-content: space-between; gap: 12px; }
	.report-values span { color: #bbb; }
	.report-block + .report-block { margin-top: 12px; }
	.warn-card { outline: 1px solid #f0c36a; }
	.import-options {
		display: grid;
		gap: 8px;
		margin-top: 12px;
	}
	.import-options label {
		display: grid;
		gap: 4px;
		color: #bbb;
		font-size: 12px;
	}
	.import-options select {
		border: 0;
		border-radius: 10px;
		background: #333;
		color: #fff;
		padding: 8px 10px;
	}
	.convert-card {
		max-width: 480px;
	}
	.convert-card p { color: #bbb; }
	.convert-form {
		display: flex;
		flex-direction: column;
		gap: 12px;
		margin-top: 12px;
	}
	.convert-form input {
		border: 0;
		border-radius: 10px;
		background: #333;
		color: #fff;
		padding: 10px 12px;
		font-size: 16px;
	}
	.report-wait {
		flex: 1;
		display: flex;
		flex-direction: column;
		align-items: center;
		justify-content: center;
		gap: 12px;
		background: #2a2a2a;
		border-radius: 18px;
		color: #f2f2f2;
		padding: 28px;
	}
	.report-wait strong { font-size: 42px; }
	.report-wait .progress-track { width: min(420px, 80%); }
	.prepare-bar { justify-content: flex-start; }
	.prepare-bar span { flex: 1; }
	@media (max-width: 900px) {
		.library { grid-template-columns: 1fr; overflow: auto; }
		.steps { flex-direction: column; }
		.sequence-bar { flex-direction: column; align-items: stretch; }
		.report-results { grid-template-columns: 1fr; }
	}
</style>
