export const NULL_STREAM_UUID = '00000000-0000-0000-0000-000000000000';

const STREAM_UUID_PATTERN = /^[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12}$/;

export function isLiveStreamUUID(uuid: unknown): boolean {
	const value = (uuid ?? '').toString().trim();
	return STREAM_UUID_PATTERN.test(value) && value.toLowerCase() !== NULL_STREAM_UUID;
}

export function cameraStreamURL(uuid: string, app?: { getStreamURL?: (id: string) => string } | null): string {
	if (!isLiveStreamUUID(uuid))
		return '';
	if (app && typeof app.getStreamURL === 'function')
		return app.getStreamURL(uuid);
	if (typeof window !== 'undefined' && (window.location.port === '5173' || window.location.port === '5174'))
		return `http://localhost:8869/stream/${uuid}`;
	return `/stream/${uuid}`;
}

export function findLiveCameraStreamUUID(app: any): string {
	const pages = app?.AppContent?.Pages || [];
	const stack: any[] = [];
	for (const page of pages)
		stack.push(...(page?.modules || []));

	while (stack.length > 0) {
		const module = stack.pop();
		if (!module)
			continue;
		if (module.type === 'videostream' && isLiveStreamUUID(module.streamresource))
			return String(module.streamresource);
		if (Array.isArray(module.modules))
			stack.push(...module.modules);
	}
	return '';
}

export function cameraWindowURL(uuid: string): string {
	const params = new URLSearchParams();
	params.set('camera', '1');
	if (isLiveStreamUUID(uuid))
		params.set('stream', uuid);
	const path = typeof window !== 'undefined' ? window.location.pathname : '/';
	return `${path}?${params.toString()}`;
}

export function openCameraWindow(uuid: string): Window | null {
	if (typeof window === 'undefined')
		return null;
	const popup = window.open(
		cameraWindowURL(uuid),
		'mastrex-camera',
		'popup=yes,width=960,height=720,resizable=yes,scrollbars=no'
	);
	if (popup)
		popup.focus();
	return popup;
}

export function readCameraWindowRequest(search: string): { active: boolean; streamUUID: string } {
	const params = new URLSearchParams(search.startsWith('?') ? search.slice(1) : search);
	return {
		active: params.get('camera') === '1',
		streamUUID: params.get('stream') || '',
	};
}
