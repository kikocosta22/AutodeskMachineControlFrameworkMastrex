const ACTIVE = new Set(['inspecting', 'analyzing', 'supporting', 'slicing', 'cancelling']);

const STATUS_LABEL: Record<string, string> = {
	inspecting: 'Inspecting model',
	analyzing: 'Analyzing support regions',
	supporting: 'Generating supports',
	slicing: 'Slicing model',
	cancelling: 'Cancelling preparation',
	succeeded: 'Preparation finished',
	failed: 'Preparation failed'
};

export const prepareStatus = $state({
	online: false,
	active: false,
	error: false,
	percent: 0,
	message: 'Slicer, support and import tool starting…',
	detail: ''
});

let timer: ReturnType<typeof setInterval> | null = null;
let token = '';
let heldError = '';
let heldFromServer = false;

function prepareOrigin () {
	return `${location.protocol}//${location.hostname}:8871`;
}

function setStatus (online: boolean, active: boolean, percent: number, message: string, detail = '', error = false) {
	prepareStatus.online = online;
	prepareStatus.active = active;
	prepareStatus.error = error;
	prepareStatus.percent = Math.max(0, Math.min(100, Math.round(percent)));
	prepareStatus.message = message;
	prepareStatus.detail = detail && detail !== message ? detail : '';
}

export function formatActionError (value: any) {
	const text = String(value?.message || value || 'The action could not be completed.').trim();
	const code = (text.match(/\b[A-Z][A-Z0-9_]{5,}\b/) || [])[0] || '';
	if (text.includes('PACKAGE_MACHINE_PROFILE_MISMATCH') || text.includes('SLC_PACKAGE_SCHEMA'))
		return {
			message: 'Action error · this job was prepared for a different machine profile',
			detail: text
		};
	if (text.includes('SLC_CONTOUR_TOO_FEW_VERTICES'))
		return {
			message: 'Action errors (1) · SLC_CONTOUR_TOO_FEW_VERTICES',
			detail: 'Open the recorded details and export diagnostics if the issue persists.'
		};
	if (text.includes('JOB_IMPORT_NAME_MISMATCH'))
		return {
			message: 'Action errors (1) · imported job name did not match the selected file',
			detail: 'Try importing the file again.'
		};
	return {
		message: code ? `Action errors (1) · ${code}` : 'Action errors (1)',
		detail: text.includes('Open the recorded details')
			? text
			: `${text} Open the recorded details and export diagnostics if the issue persists.`
	};
}

export function reportPrepareError (value: any) {
	const formatted = formatActionError(value);
	heldError = formatted.detail || formatted.message;
	heldFromServer = false;
	setStatus(prepareStatus.online, false, 0, formatted.message, formatted.detail, true);
}

export function clearPrepareError () {
	heldError = '';
	heldFromServer = false;
	if (prepareStatus.error)
		setStatus(prepareStatus.online, false, 0, 'Slicer, support and import tool ready');
}

function progressFromFile (value: any) {
	if (value == null || value === '')
		return { percent: 0, detail: 'Reading job file' };
	if (typeof value === 'string') {
		const match = value.match(/(\d+)\s*(?:of|\/)\s*(\d+)/i);
		if (match) {
			const current = Number(match[1]);
			const total = Number(match[2]);
			return { percent: total > 0 ? (current * 100) / total : 0, detail: value };
		}
		return { percent: 0, detail: value };
	}
	if (typeof value === 'object') {
		const current = Number(value.current ?? value.percent ?? 0);
		const total = Number(value.total ?? 0);
		return {
			percent: total > 0 ? (current * 100) / total : (Number.isFinite(current) ? current : 0),
			detail: String(value.stage || value.detail || value.message || 'Reading job file')
		};
	}
	return { percent: 0, detail: String(value) };
}

async function sessionToken () {
	if (token) return token;
	const response = await fetch(prepareOrigin() + '/session');
	const value = await response.json();
	if (!response.ok || !value.token)
		throw Error('Slicer, support and import tool is not ready');
	token = value.token;
	return token;
}

async function prepareGet (path: string) {
	const auth = await sessionToken();
	const response = await fetch(prepareOrigin() + path, {
		headers: { Authorization: 'Bearer ' + auth }
	});
	if (response.status === 401 || response.status === 403)
		token = '';
	const value = await response.json();
	if (!response.ok)
		throw Error(value.error || 'Slicer, support and import tool request failed');
	return value;
}

async function refreshPrepareStatus () {
	try {
		const [slice, state, convert] = await Promise.all([
			prepareGet('/api/slice'),
			prepareGet('/api/state'),
			prepareGet('/api/convert-progress').catch(() => null)
		]);

		if (convert?.active) {
			heldError = '';
			heldFromServer = false;
			const detail = String(convert.detail || 'Converting to 3MF');
			const percent = Number(convert.percent) || 0;
			setStatus(true, true, percent, percent > 0 ? `${detail} · ${Math.round(percent)}%` : detail);
			return;
		}

		if (ACTIVE.has(slice?.status)) {
			heldError = '';
			heldFromServer = false;
			const label = STATUS_LABEL[slice.status] || 'Preparing model';
			const detail = String(slice.detail || '').trim();
			const text = detail || label;
			const percent = Number(slice.progress) || 0;
			setStatus(true, true, percent, percent > 0 ? `${text} · ${Math.round(percent)}%` : text);
			return;
		}

		if (state?.file_loading) {
			heldError = '';
			heldFromServer = false;
			const parsed = progressFromFile(state.file_progress);
			const text = parsed.detail || 'Importing job';
			setStatus(true, true, parsed.percent, parsed.percent > 0 ? `${text} · ${Math.round(parsed.percent)}%` : text);
			return;
		}

		if (state?.file_error) {
			const formatted = formatActionError(state.file_error);
			heldError = formatted.detail || formatted.message;
			heldFromServer = true;
			setStatus(true, false, 0, formatted.message, formatted.detail, true);
			return;
		}

		if (slice?.status === 'failed') {
			const formatted = formatActionError(slice.error || slice.detail || 'Slicing failed');
			heldError = formatted.detail || formatted.message;
			heldFromServer = true;
			setStatus(true, false, 0, formatted.message, formatted.detail, true);
			return;
		}

		if (String(convert?.detail || '') === '3MF conversion failed') {
			heldError = '3MF conversion failed';
			heldFromServer = true;
			setStatus(true, false, 0, 'Action errors (1) · 3MF conversion failed', '3MF conversion failed', true);
			return;
		}

		if (heldFromServer)
			heldError = '';
		heldFromServer = false;

		if (heldError) {
			const formatted = formatActionError(heldError);
			setStatus(true, false, 0, formatted.message, formatted.detail, true);
			return;
		}

		setStatus(true, false, 0, 'Slicer, support and import tool ready');
	} catch {
		token = '';
		setStatus(false, false, 0, 'Slicer, support and import tool offline');
	}
}

export function requestPrepareStatusRefresh () {
	return refreshPrepareStatus();
}

export function startPrepareStatusPoll () {
	if (timer) return;
	void refreshPrepareStatus();
	timer = setInterval(() => { void refreshPrepareStatus(); }, 800);
}

export function stopPrepareStatusPoll () {
	if (timer) {
		clearInterval(timer);
		timer = null;
	}
	token = '';
	heldError = '';
	heldFromServer = false;
}
