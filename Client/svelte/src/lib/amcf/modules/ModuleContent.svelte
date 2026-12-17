<script lang="ts">
	import ModuleFactory from '../ModuleFactory.svelte';
	import * as Card from '$lib/components/ui/card/index.js';
	import { useModuleTick } from '$lib/amcf/poll.svelte';

	let { module, app }: { module: any; app: any } = $props();
	const poll = useModuleTick(() => module);

	let isCard = $derived.by(() => {
		poll.v;
		return module.cardstyle === 'elevated' ||
			module.cardstyle === 'outlined' ||
			module.cardstyle === 'tinted';
	});
	let isGroupbox = $derived.by(() => { poll.v; return module.cardstyle === 'groupbox'; });
	// "outlined" renders as a telemetry tile, "tinted" as the brand-coloured feature card.
	// The tinted card re-points the text tokens so nested modules stay legible on red.
	let cardClass = $derived.by(() => {
		poll.v;
		if (module.cardstyle === 'outlined') return 'bg-tile text-tile-foreground border-0 shadow-none py-3 gap-1.5';
		if (module.cardstyle === 'tinted') return 'bg-gradient-to-br from-brand-bright to-brand-deep text-white border-0 shadow-none py-3.5 gap-1.5';
		if (module.cardstyle === 'elevated') return 'py-4 gap-2 shadow-sm';
		return '';
	});
	let cardStyle = $derived.by(() => {
		poll.v;
		if (module.cardstyle === 'tinted') return '--foreground: #ffffff; --muted-foreground: #ffe8e4; --border: rgba(255, 255, 255, 0.25);';
		return '';
	});
	let isCompactCard = $derived.by(() => { poll.v; return module.cardstyle === 'outlined' || module.cardstyle === 'tinted'; });
	let title = $derived.by(() => { poll.v; return module.title || ''; });
	let subtitle = $derived.by(() => { poll.v; return module.subtitle || ''; });
	let visible = $derived.by(() => { poll.v; return module.visible !== false; });
	let modules = $derived.by(() => { poll.v; return [...(module.modules || [])]; });
	// Grid cells with scrollbars=1 scroll at the cell wrapper (AMCModule_Grid), so the
	// card body stays overflow-hidden there. Compact tiles use a soft auto scrollbar only
	// when content is taller than the tile (e.g. Filter with Chamber/Gas/Plate rows).
	let inScrollableGridCell = $derived.by(() => {
		poll.v;
		return module.scrollbars === true || module.scrollbars === 1 || module.scrollbars === '1';
	});
	let bodyOverflow = $derived.by(() => {
		poll.v;
		if (inScrollableGridCell) return 'overflow-hidden';
		if (isCompactCard) return 'overflow-y-auto overflow-x-hidden amcf-card-scroll';
		if (module.cardstyle === 'elevated') return 'overflow-y-auto overflow-x-hidden amcf-card-scroll';
		return 'overflow-hidden';
	});
	let allowScroll = $derived(bodyOverflow.includes('overflow-y-auto'));
</script>

{#if visible && isGroupbox}
	<fieldset class="relative mt-2.5 rounded-lg border border-border px-3.5 pb-3 pt-4 bg-card">
		{#if title}
			<legend class="px-2 text-sm font-semibold">{title}</legend>
		{/if}
		{#if subtitle}
			<p class="text-sm text-muted-foreground mb-2">{subtitle}</p>
		{/if}
		<div class="flex flex-col gap-2 w-full">
			{#each modules as child (child.uuid)}
				<ModuleFactory module={child} {app} />
			{/each}
		</div>
	</fieldset>
{:else if visible && isCard}
	<Card.Root class="flex flex-col h-full min-h-0 {cardClass}" style={cardStyle}>
		{#if title}
			<Card.Header class="pb-0.5 {isCompactCard ? 'px-4' : 'px-5'}">
				<Card.Title class={isCompactCard ? 'font-medium text-[clamp(13px,1.15vw,15px)] leading-tight text-muted-foreground' : 'font-medium text-[16px]'}>{title}</Card.Title>
				{#if subtitle}
					<Card.Description>{subtitle}</Card.Description>
				{/if}
			</Card.Header>
		{/if}
		<Card.Content class="flex-1 min-h-0 {bodyOverflow} flex flex-col gap-2 {isCompactCard ? 'px-4 justify-end' : 'px-5'}">
			{#each modules as child (child.uuid)}
				<ModuleFactory module={child} {app} />
			{/each}
		</Card.Content>
	</Card.Root>
{:else if visible}
	<div class="flex flex-col h-full w-full gap-1">
		{#if title}
			<h3 class="text-xl sm:text-2xl font-medium tracking-tight text-foreground px-1">{title}</h3>
		{/if}
		{#if subtitle}
			<p class="text-sm text-muted-foreground px-1">{subtitle}</p>
		{/if}
		<div class="flex-1 min-h-0 flex flex-col gap-2 w-full {allowScroll ? 'overflow-y-auto amcf-card-scroll' : 'overflow-hidden'}">
			{#each modules as child (child.uuid)}
				<ModuleFactory module={child} {app} />
			{/each}
		</div>
	</div>
{/if}
