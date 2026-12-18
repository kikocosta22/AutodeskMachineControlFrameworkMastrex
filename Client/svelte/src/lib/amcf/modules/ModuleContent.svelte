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
	let cardClass = $derived.by(() => {
		poll.v;
		if (module.cardstyle === 'outlined') return 'bg-tile text-tile-foreground border-0 shadow-none py-2 gap-1';
		if (module.cardstyle === 'tinted') return 'bg-gradient-to-br from-brand-bright to-brand-deep text-white border-0 shadow-none py-2 gap-1';
		if (module.cardstyle === 'elevated') return 'py-2.5 gap-1 shadow-sm';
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
	// Only scroll when the grid/content explicitly requests it. Soft-scrolling every
	// card produced nested scrollbars and clipped operational controls at 100% zoom.
	let wantsScroll = $derived.by(() => {
		poll.v;
		return module.scrollbars === true || module.scrollbars === 1 || module.scrollbars === '1';
	});
	let bodyOverflow = $derived(wantsScroll
		? 'overflow-y-auto overflow-x-hidden amcf-card-scroll'
		: 'overflow-hidden');
</script>

{#if visible && isGroupbox}
	<fieldset class="relative mt-2 rounded-lg border border-border px-3 pb-2.5 pt-3.5 bg-card">
		{#if title}
			<legend class="px-1.5 hmi-card-title">{title}</legend>
		{/if}
		{#if subtitle}
			<p class="hmi-label mb-1.5">{subtitle}</p>
		{/if}
		<div class="flex flex-col gap-1.5 w-full min-w-0">
			{#each modules as child (child.uuid)}
				<ModuleFactory module={child} {app} />
			{/each}
		</div>
	</fieldset>
{:else if visible && isCard}
	<Card.Root class="flex flex-col h-full min-h-0 min-w-0 rounded-[var(--amcf-radius-card)] {cardClass}" style={cardStyle}>
		{#if title}
			<Card.Header class="pb-0 shrink-0 {isCompactCard ? 'px-2.5' : 'px-3'}">
				<Card.Title class={isCompactCard ? 'hmi-label !font-medium' : 'hmi-card-title'}>{title}</Card.Title>
				{#if subtitle}
					<Card.Description class="text-[12px] leading-snug">{subtitle}</Card.Description>
				{/if}
			</Card.Header>
		{/if}
		<Card.Content class="flex-1 min-h-0 min-w-0 {bodyOverflow} flex flex-col gap-1.5 justify-start {isCompactCard ? 'px-2.5' : 'px-3'}">
			{#each modules as child, index (child.uuid)}
				{@const isImage = child.type === 'image'}
				{@const pinBottom = !isImage && index === modules.length - 1 && modules.length > 1 && modules.some((m: any) => m.type === 'buttongroup')}
				<div
					class="w-full min-w-0 flex flex-col
						{isImage ? 'flex-1 min-h-0' : 'shrink-0'}
						{pinBottom ? 'mt-auto' : ''}"
				>
					<ModuleFactory module={child} {app} />
				</div>
			{/each}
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
		<div class="flex-1 min-h-0 min-w-0 flex flex-col gap-1 w-full {bodyOverflow}">
			{#each modules as child (child.uuid)}
				<ModuleFactory module={child} {app} />
			{/each}
		</div>
	</div>
{/if}
