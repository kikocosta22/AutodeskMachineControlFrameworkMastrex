<script lang="ts">
	import { getContext } from 'svelte';
	import { useModuleTick } from '$lib/amcf/poll.svelte';
	import { jobProgressPercent } from '$lib/amcf/jobProgress';

	let { module }: { module: any; app?: any } = $props();
	const poll = useModuleTick(() => module);
	const fillFn = getContext<(() => boolean) | undefined>('amcfFill');

	let visible = $derived.by(() => { poll.v; return module.visible !== false; });
	let title = $derived.by(() => { poll.v; return module.title || ''; });
	let rows = $derived.by(() => { poll.v; return [...(module.rows || [])]; });
	// Machine Control banner must stay fully readable; filling it clipped the lower rows.
	let strip = $derived.by(() => { poll.v; return module.name === 'mcbannerlist'; });
	let fill = $derived(!strip && (fillFn ? fillFn() : false));
	let progressRows = $derived(rows.filter((row: any) => (row.display || '') === 'progress'));
	let detailRows = $derived(rows.filter((row: any) => (row.display || '') !== 'progress'));

	// Untitled dense lists stay two-column unless the card asks the list to fill.
	// A titled list is an iOS Settings group and stays one column.
	let useStatusGrid = $derived.by(() => {
		poll.v;
		if (title || fill || strip) return false;
		const labeled = detailRows.filter((r: any) => !!r.label);
		const readings = detailRows.filter((r: any) => !r.label);
		return readings.length === 0 && labeled.length >= 4;
	});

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
	<div class="flex flex-col w-full min-w-0 {fill ? 'h-full min-h-0 flex-1 gap-1.5' : 'gap-0.5 shrink-0'}">
		{#if title}
			<div class="hmi-label mb-0.5 shrink-0 {fill ? 'px-1' : ''}">{title}</div>
		{/if}
		{#if rows.length === 0}
			<div class="text-[13px] text-muted-foreground py-1.5">{module.loadingtext || 'No status available.'}</div>
		{:else}
			{#each progressRows as row, index (`progress:${index}:${row.label}`)}
				{@const percent = jobProgressPercent(row.value)}
				{@const radius = 34}
				{@const circumference = 2 * Math.PI * radius}
				<div class="flex items-center gap-3 py-1.5 shrink-0">
					<svg class="h-[84px] w-[84px] shrink-0 -rotate-90" viewBox="0 0 84 84" role="img" aria-label={`Job progress ${Math.round(percent)} percent`}>
						<circle cx="42" cy="42" r={radius} fill="none" stroke="currentColor" class="text-border" stroke-width="8"/>
						<circle
							cx="42"
							cy="42"
							r={radius}
							fill="none"
							stroke="currentColor"
							class="text-brand"
							stroke-width="8"
							stroke-linecap="round"
							stroke-dasharray={circumference}
							stroke-dashoffset={circumference * (1 - percent / 100)}
						/>
					</svg>
					<div class="min-w-0">
						<div class="text-[28px] font-semibold tabular-nums leading-none">{Math.round(percent)}%</div>
						<div class="text-[12px] text-muted-foreground mt-1">{row.label || 'Progress'}</div>
					</div>
				</div>
			{/each}
			<div
				class="min-w-0 min-h-0
					{strip
						? 'grid grid-cols-2 sm:grid-cols-4 gap-2'
						: fill
							? 'flex-1 flex flex-col overflow-hidden rounded-[12px] bg-background/55 dark:bg-black/25'
							: useStatusGrid
								? 'grid grid-cols-2 gap-x-4 gap-y-0'
								: 'flex flex-col'}"
			>
				{#each detailRows as row, index (`${index}:${row.label}`)}
					{#if !row.label}
						{@const reading = renderReading(row)}
						<div class="py-0.5 leading-none col-span-full {fill ? 'flex-1 min-h-[40px] flex items-center px-3' : ''}">
							<span class="hmi-telemetry" style={reading.style}>{reading.value || '—'}</span>
							{#if reading.unit}
								<span class="text-[12px] font-medium text-muted-foreground ml-1">{reading.unit}</span>
							{/if}
						</div>
					{:else}
						{@const r = renderRow(row)}
						{#if strip}
							<div class="min-w-0 rounded-[12px] bg-background/70 dark:bg-black/30 px-3 py-2 flex flex-col justify-center gap-1.5 min-h-[64px]">
								<span class="text-[12px] font-medium text-foreground/80 leading-none truncate">{row.label}</span>
								{#if r.pill}
									<span
										class="inline-flex items-center justify-center self-start rounded-full px-2.5 py-1 text-[13px] font-semibold tabular-nums max-w-full truncate"
										style={r.style}
										title={r.text}
									>{r.text}</span>
								{:else}
									<span class="text-[15px] font-semibold tabular-nums leading-none truncate" title={r.text}>{r.text || '—'}</span>
								{/if}
							</div>
						{:else}
						<!-- iOS Settings-style row: label left, status right, aligned pills -->
						<div
							class="grid grid-cols-[minmax(0,1fr)_auto] items-center gap-2
								border-b border-border/40 last:border-b-0
								{fill
									? 'flex-1 min-h-[36px] px-3'
									: title
										? 'min-h-[28px] px-0.5'
										: 'min-h-[22px] px-0.5'}"
						>
							<span class="{fill ? 'text-[13px]' : title ? 'text-[12px]' : 'text-[11px]'} text-muted-foreground leading-none truncate">{row.label}</span>
							{#if r.pill}
								<span
									class="inline-flex items-center justify-center rounded-full px-2.5 py-0.5 font-semibold tabular-nums shrink-0 max-w-[11rem] truncate
										{fill ? 'text-[12px] min-h-[22px]' : title ? 'text-[11px]' : 'text-[10px]'}"
									style={r.style}
									title={r.text}
								>{r.text}</span>
							{:else}
								<span
									class="{fill ? 'text-[15px] font-semibold' : title ? 'text-[12px]' : 'text-[11px]'} tabular-nums text-right leading-none truncate max-w-[12rem]"
									title={r.text}
								>{r.text}</span>
							{/if}
						</div>
						{/if}
					{/if}
				{/each}
			</div>
		{/if}
	</div>
{/if}
