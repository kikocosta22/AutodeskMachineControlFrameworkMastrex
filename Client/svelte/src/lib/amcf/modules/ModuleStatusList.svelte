<script lang="ts">
	import { useModuleTick } from '$lib/amcf/poll.svelte';

	let { module }: { module: any; app?: any } = $props();
	const poll = useModuleTick(() => module);

	let visible = $derived.by(() => { poll.v; return module.visible !== false; });
	let title = $derived.by(() => { poll.v; return module.title || ''; });
	let rows = $derived.by(() => { poll.v; return [...(module.rows || [])]; });

	// Semantic status colors come from theme tokens (defined per light/dark in
	// core/theme/tokens.css and overridable via a server theme), so the pills
	// follow the active color scheme and stay consistent across clients.
	const severityStyle: Record<string, string> = {
		success: 'background: var(--amcf-status-success-bg); color: var(--amcf-status-success-fg);',
		warning: 'background: var(--amcf-status-warning-bg); color: var(--amcf-status-warning-fg);',
		error: 'background: var(--amcf-status-error-bg); color: var(--amcf-status-error-fg);',
		info: 'background: var(--amcf-status-info-bg); color: var(--amcf-status-info-fg);',
		neutral: 'background: var(--amcf-status-neutral-bg); color: var(--amcf-status-neutral-fg);',
	};

	function isTruthy(value: string): boolean {
		const v = (value ?? '').toString().trim().toLowerCase();
		return !(v === '' || v === '0' || v === 'false' || v === 'off' || v === 'no');
	}

	interface RowRender {
		pill: boolean;
		text: string;
		style: string;
	}

	function severityOf(row: any): string {
		const s = (row.severity ?? '').toString().trim().toLowerCase();
		return s === 'ok' ? 'success' : s;
	}

	function renderRow(row: any): RowRender {
		const r = renderRowValue(row);
		// An explicit row severity (severity / sync:severity) colors the value as a pill.
		const severity = severityOf(row);
		if (severity && severityStyle[severity])
			return { pill: true, text: r.text, style: severityStyle[severity] };
		return r;
	}

	function renderRowValue(row: any): RowRender {
		const value = (row.value ?? '').toString();
		const display = (row.display || 'text').toString();

		if (display === 'number') {
			const unit = row.unit ? ` ${row.unit}` : '';
			return { pill: false, text: `${value}${unit}`, style: '' };
		}

		if (display === 'text') {
			return { pill: false, text: value, style: '' };
		}

		if (display === 'map') {
			const maps = row.maps || [];
			const match = maps.find((m: any) => (m.value ?? '').toString() === value);
			if (match) {
				return { pill: true, text: match.text ?? value, style: severityStyle[match.severity] || severityStyle.neutral };
			}
			return { pill: true, text: value, style: severityStyle.neutral };
		}

		// boolean presets
		const on = isTruthy(value);
		if (display === 'yesno') {
			return { pill: true, text: on ? 'Yes' : 'No', style: on ? severityStyle.success : severityStyle.neutral };
		}
		if (display === 'openclosed') {
			return { pill: true, text: on ? 'Opened' : 'Closed', style: on ? severityStyle.success : severityStyle.neutral };
		}
		if (display === 'leftright') {
			return { pill: true, text: on ? 'Right' : 'Left', style: severityStyle.neutral };
		}
		// default: onoff
		return { pill: true, text: on ? 'On' : 'Off', style: on ? severityStyle.success : severityStyle.neutral };
	}

	const severityText: Record<string, string> = {
		success: 'color: var(--amcf-status-success-fg);',
		warning: 'color: var(--amcf-status-warning-fg);',
		error: 'color: var(--amcf-status-error-fg);',
		info: 'color: var(--amcf-status-info-fg);',
	};

	interface ReadingRender {
		value: string;
		unit: string;
		style: string;
	}

	// A row without a label is shown as a large reading (telemetry tile style); its
	// colour follows the row severity or the matched map entry, like the pills do.
	function renderReading(row: any): ReadingRender {
		const display = (row.display || 'text').toString();
		let severity = severityOf(row);
		if (display === 'number')
			return { value: (row.value ?? '').toString(), unit: row.unit || '', style: severityText[severity] || '' };

		const r = renderRowValue(row);
		if (!severity && display === 'map') {
			const match = (row.maps || []).find((m: any) => (m.value ?? '').toString() === (row.value ?? '').toString());
			severity = match?.severity || '';
		}
		return { value: r.text, unit: '', style: severityText[severity] || '' };
	}
</script>

{#if visible}
	<div class="flex flex-col w-full min-w-0 gap-0.5 shrink-0">
		{#if title}
			<div class="hmi-label mb-0.5">{title}</div>
		{/if}
		<div class="flex flex-col min-w-0">
			{#if rows.length === 0}
				<div class="text-[13px] text-muted-foreground py-1.5">{module.loadingtext || 'No status available.'}</div>
			{:else}
				{#each rows as row, index (`${index}:${row.label}`)}
					{#if !row.label}
						{@const reading = renderReading(row)}
						<div class="py-0.5 leading-none">
							<span class="hmi-telemetry" style={reading.style}>{reading.value || '—'}</span>
							{#if reading.unit}
								<span class="text-[12px] font-medium text-muted-foreground ml-1">{reading.unit}</span>
							{/if}
						</div>
					{:else}
					{@const r = renderRow(row)}
					<div class="flex items-center gap-2 py-0 border-b last:border-b-0 border-border/40 min-h-[22px]">
						<span class="flex-1 text-[12px] text-muted-foreground leading-none min-w-0 truncate">{row.label}</span>
						{#if r.pill}
							<span class="inline-block rounded-md px-1.5 py-0.5 text-[11px] font-semibold tabular-nums shrink-0 max-w-[60%] truncate" style={r.style} title={r.text}>{r.text}</span>
						{:else}
							<span
								class="text-[13px] tabular-nums shrink-0 text-right max-w-[60%] leading-snug whitespace-pre-wrap break-words"
								title={r.text}
							>{r.text}</span>
						{/if}
					</div>
					{/if}
				{/each}
			{/if}
		</div>
	</div>
{/if}
