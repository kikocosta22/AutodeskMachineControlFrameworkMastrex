<script lang="ts">
	import ModuleSlot from '../ModuleSlot.svelte';
	import * as Card from '$lib/components/ui/card/index.js';
	import { useModuleTick } from '$lib/amcf/poll.svelte';
	import {
		cardChildLayout,
		cardGrowsWithContent,
		cardHasInternalFill,
		orderedCardModules,
	} from '$lib/amcf/cardLayout';

	let { module, app }: { module: any; app: any } = $props();
	const poll = useModuleTick(() => module);

	let isCard = $derived.by(() => {
		poll.v;
		return module.cardstyle === 'elevated' ||
			module.cardstyle === 'outlined' ||
			module.cardstyle === 'tinted';
	});
	let isGroupbox = $derived.by(() => { poll.v; return module.cardstyle === 'groupbox'; });
	let cardClass = $derived.by(() => {
		poll.v;
		if (module.cardstyle === 'outlined') return 'bg-tile text-tile-foreground border-0 shadow-none py-2.5 gap-1.5';
		if (module.cardstyle === 'tinted') return 'bg-gradient-to-br from-brand-bright to-brand-deep text-white border-0 shadow-none py-2.5 gap-1.5';
		if (module.cardstyle === 'elevated') return 'py-3 gap-1.5 shadow-sm';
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
	let modules = $derived.by(() => { poll.v; return orderedCardModules([...(module.modules || [])]); });
	let fillsInternally = $derived(cardHasInternalFill(modules));
	let hasBanners = $derived(modules.some((m: any) => m?.type === 'statusbanner'));
	// Only scroll when the grid/content explicitly requests it. Soft-scrolling every
	// card produced nested scrollbars and clipped operational controls at 100% zoom.
	// Cards that fill a list and also show warning banners may still need a short scroll
	// so the banners stay reachable when the viewport is tight.
	let wantsScroll = $derived.by(() => {
		poll.v;
		return module.scrollbars === true || module.scrollbars === 1 || module.scrollbars === '1';
	});
	let growsWithContent = $derived(cardGrowsWithContent(module, wantsScroll));
	let bodyOverflow = $derived((wantsScroll && !fillsInternally) || (fillsInternally && hasBanners)
		? 'overflow-y-auto overflow-x-hidden amcf-card-scroll'
		: 'overflow-hidden');

	function slotClass(child: any): string {
		const layout = cardChildLayout(child, modules);
		// A hidden nested group renders nothing and must not take up space.
		if (layout === 'grow' && child?.type === 'content') return 'flex-1 min-h-0 [&:not(:has(>*))]:hidden';
		if (layout === 'grow') return 'flex-1 min-h-0';
		if (layout === 'cta') return 'shrink-0 mt-auto';
		return 'shrink-0';
	}

	function slotFill(child: any): boolean {
		return cardChildLayout(child, modules) === 'grow';
	}
</script>

{#snippet moduleStack()}
	{#each modules as child (child.uuid)}
		<div class="w-full min-w-0 flex flex-col {slotClass(child)}">
			<ModuleSlot module={child} {app} fill={slotFill(child)} />
		</div>
	{/each}
{/snippet}

{#if visible && isGroupbox}
	<fieldset class="relative mt-2 rounded-lg border border-border px-3 pb-2.5 pt-3.5 bg-card">
		{#if title}
			<legend class="px-1.5 hmi-card-title">{title}</legend>
		{/if}
		{#if subtitle}
			<p class="hmi-label mb-1.5">{subtitle}</p>
		{/if}
		<div class="flex flex-col gap-1.5 w-full min-w-0">
			{@render moduleStack()}
		</div>
	</fieldset>
{:else if visible && isCard}
	<Card.Root class="flex flex-col min-w-0 rounded-[var(--amcf-radius-card)] {growsWithContent ? '' : 'h-full min-h-0'} {cardClass}" style={cardStyle}>
		{#if title}
			<Card.Header class="pb-0 shrink-0 {isCompactCard ? 'px-3' : 'px-3.5'}">
				<Card.Title class={isCompactCard ? 'hmi-label !font-medium' : 'hmi-card-title'}>{title}</Card.Title>
				{#if subtitle}
					<Card.Description class="text-[12px] leading-snug">{subtitle}</Card.Description>
				{/if}
			</Card.Header>
		{/if}
		<Card.Content class="min-w-0 {growsWithContent ? '' : 'flex-1 min-h-0'} {bodyOverflow} flex flex-col gap-2 justify-start {isCompactCard ? 'px-3' : 'px-3.5'}">
			{@render moduleStack()}
		</Card.Content>
	</Card.Root>
{:else if visible}
	<div class="flex flex-col h-full w-full min-h-0 min-w-0 gap-1">
		{#if title}
			<h3 class="hmi-section-title text-foreground px-0.5 shrink-0">{title}</h3>
		{/if}
		{#if subtitle}
			<p class="hmi-label px-0.5 shrink-0">{subtitle}</p>
		{/if}
		<div class="flex-1 min-h-0 min-w-0 flex flex-col gap-2 w-full {bodyOverflow}">
			{@render moduleStack()}
		</div>
	</div>
{/if}
