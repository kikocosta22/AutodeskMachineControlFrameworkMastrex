/** Clamp a status-list progress value to a 0–100 percentage. */
export function jobProgressPercent(value: unknown): number {
	const text = String(value ?? '').replace('%', '').trim();
	const parsed = Number(text);
	if (!Number.isFinite(parsed))
		return 0;
	return Math.max(0, Math.min(100, parsed));
}
