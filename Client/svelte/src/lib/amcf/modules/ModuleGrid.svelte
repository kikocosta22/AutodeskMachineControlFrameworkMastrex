<script lang="ts">
	import ModuleFactory from '../ModuleFactory.svelte';
	import { useModuleTick } from '$lib/amcf/poll.svelte';

	let { module, app }: { module: any; app: any } = $props();
	const poll = useModuleTick(() => module);

	let visible = $derived.by(() => { poll.v; return module.visible !== false; });
	let cssstyle = $derived.by(() => { poll.v; return module.cssstyle || ''; });
	let sections = $derived.by(() => { poll.v; return [...(module.sections || [])]; });
	let columns = $derived.by(() => { poll.v; return [...(module.columns || [])]; });
	let rows = $derived.by(() => { poll.v; return [...(module.rows || [])]; });

	// Two free columns in a single-row grid → allow a drag splitter (Library 60/40).
	let canSplit = $derived(
		columns.length === 2 &&
		rows.length === 1 &&
		columns.every((c: any) => c.unit === 'free') &&
		sections.length >= 2
	);

	const STORAGE_PREFIX = 'amcf.grid.split.';
	let leftFr = $state(3);
	let rightFr = $state(2);
	let splitReady = $state(false);
	let gridEl: HTMLDivElement | undefined = $state();
	let dragging = $state(false);

	$effect(() => {
		if (!canSplit || splitReady) return;
		const key = STORAGE_PREFIX + (module.name || module.uuid || 'grid');
		try {
			const raw = localStorage.getItem(key);
			if (raw) {
				const parsed = JSON.parse(raw);
				if (typeof parsed.left === 'number' && typeof parsed.right === 'number') {
					leftFr = parsed.left;
					rightFr = parsed.right;
					splitReady = true;
					return;
				}
			}
		} catch { /* ignore */ }
		leftFr = Number(columns[0]?.width) || 3;
		rightFr = Number(columns[1]?.width) || 2;
		splitReady = true;
	});

	let splitStyle = $derived.by(() => {
		if (!canSplit) return cssstyle;
		// Replace template-columns while keeping areas/rows from the core module.
		const replaced = cssstyle.replace(
			/grid-template-columns:\s*[^;]+;/,
			`grid-template-columns: minmax(0, ${leftFr}fr) 6px minmax(14rem, ${rightFr}fr);`
		);
		// Insert a gutter column between the two content columns in template-areas.
		const withGutter = replaced.replace(
			/grid-template-areas:\s*"([^"]+)"/,
			(_m, areas: string) => {
				const names = areas.trim().split(/\s+/);
				if (names.length >= 2) {
					return `grid-template-areas: "${names[0]} _split_ ${names[1]}"`;
				}
				return `grid-template-areas: "${areas}"`;
			}
		);
		return withGutter;
	});

	function persist () {
		const key = STORAGE_PREFIX + (module.name || module.uuid || 'grid');
		try {
			localStorage.setItem(key, JSON.stringify({ left: leftFr, right: rightFr }));
		} catch { /* ignore */ }
	}

	function onPointerDown (e: PointerEvent) {
		if (!canSplit || !gridEl) return;
		dragging = true;
		(e.currentTarget as HTMLElement).setPointerCapture?.(e.pointerId);
		e.preventDefault();
	}

	function onPointerMove (e: PointerEvent) {
		if (!dragging || !gridEl) return;
		const rect = gridEl.getBoundingClientRect();
		const x = e.clientX - rect.left;
		const minLeft = rect.width * 0.35;
		const maxLeft = rect.width * 0.75;
		const clamped = Math.min(maxLeft, Math.max(minLeft, x));
		const ratio = clamped / rect.width;
		// Keep total weight ~5 so defaults stay near 3:2.
		leftFr = Math.round(ratio * 50) / 10;
		rightFr = Math.round((1 - ratio) * 50) / 10;
	}

	function onPointerUp () {
		if (!dragging) return;
		dragging = false;
		persist();
	}
</script>

{#if visible}
	<div
		bind:this={gridEl}
		class="w-full h-full min-w-0 min-h-0 relative"
		style={splitStyle}
		class:select-none={dragging}
	>
		{#each sections as section (section.uuid)}
			<div
				class="min-w-0 min-h-0 {section.scrollbars ? 'amcf-card-scroll' : ''}"
				style="min-height:0;height:100%;{section.cssstyle || ''}"
			>
				<ModuleFactory module={section} {app} />
			</div>
		{/each}
		{#if canSplit}
			<div
				class="z-20 cursor-col-resize flex items-stretch justify-center group"
				style="grid-area: _split_; min-width: 6px;"
				role="separator"
				aria-orientation="vertical"
				aria-label="Resize viewer and build library"
				onpointerdown={onPointerDown}
				onpointermove={onPointerMove}
				onpointerup={onPointerUp}
				onpointercancel={onPointerUp}
			>
				<span
					class="w-1 my-2 rounded-full bg-border group-hover:bg-primary group-active:bg-primary transition-colors
						{dragging ? 'bg-primary' : ''}"
				></span>
			</div>
		{/if}
	</div>
{/if}
