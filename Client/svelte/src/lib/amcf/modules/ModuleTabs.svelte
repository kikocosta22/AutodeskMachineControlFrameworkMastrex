<script lang="ts">
	import ModuleFactory from '../ModuleFactory.svelte';
	import DisplayScope from '../DisplayScope.svelte';
	import * as Tabs from '$lib/components/ui/tabs/index.js';
	import * as Card from '$lib/components/ui/card/index.js';
	import { useModuleTick } from '$lib/amcf/poll.svelte';

	let { module, app }: { module: any; app: any } = $props();
	const poll = useModuleTick(() => module);

	let visible = $derived.by(() => { poll.v; return module.visible !== false; });
	// Only show tabs whose (dynamic) visibility is not explicitly false. This lets
	// a tab be shown/hidden at runtime via a sync:visible expression in the config.
	let tabs = $derived.by(() => {
		poll.v;
		return [...(module.tabs || [])].filter((t: any) => t.visible !== false);
	});
	let cardstyle = $derived.by(() => { poll.v; return module.cardstyle || 'none'; });
	let isCard = $derived(cardstyle === 'elevated' || cardstyle === 'outlined' || cardstyle === 'tinted');
	let title = $derived.by(() => { poll.v; return module.title || ''; });
	let subtitle = $derived.by(() => { poll.v; return module.subtitle || ''; });
	let activeTab = $state('');

	// Keep the active tab valid: pick the first visible tab initially and whenever
	// the currently-active tab becomes hidden (e.g. it was replaced by another).
	$effect(() => {
		if (tabs.length === 0) return;
		if (!tabs.some((t: any) => t.uuid === activeTab)) {
			activeTab = tabs[0].uuid;
		}
	});

	// Tab pane scrolls only when the active child requests scrollbars (lists/logs).
	function tabNeedsScroll (tab: any): boolean {
		return tab?.scrollbars === true || tab?.scrollbars === 1 || tab?.scrollbars === '1';
	}
</script>

{#snippet tabsBody()}
	<Tabs.Root bind:value={activeTab} class="flex flex-col h-full min-h-0 w-full min-w-0 gap-2">
		<Tabs.List class="h-11 min-h-11 w-full max-w-full flex flex-nowrap items-stretch justify-stretch gap-0.5 rounded-[12px] bg-muted p-1 overflow-x-auto amcf-card-scroll shrink-0 shadow-none">
			{#each tabs as tab (tab.uuid)}
				<Tabs.Trigger
					value={tab.uuid}
					class="h-9 min-h-9 flex-1 rounded-[9px] border-0 bg-transparent px-3 text-[13px] font-semibold tracking-[-0.01em] text-muted-foreground shadow-none data-[state=active]:bg-card data-[state=active]:text-foreground data-[state=active]:shadow-sm dark:data-[state=active]:bg-[#4a4a4a] dark:data-[state=active]:text-foreground whitespace-nowrap"
				>{tab.caption || tab.name}</Tabs.Trigger>
			{/each}
		</Tabs.List>
		{#each tabs as tab (tab.uuid)}
			<Tabs.Content
				value={tab.uuid}
				class="flex-1 min-h-0 min-w-0 flex flex-col pt-0
					{tabNeedsScroll(tab) ? 'overflow-y-auto overflow-x-hidden amcf-card-scroll' : 'overflow-hidden'}"
			>
				<!-- Inactive tab content stays mounted (only hidden), so tell nested modules whether they are shown. -->
				<div class="min-w-0 flex flex-col {tabNeedsScroll(tab) ? '' : 'flex-1 min-h-0 h-full'}">
					<DisplayScope active={activeTab === tab.uuid}>
						<ModuleFactory module={tab} {app} />
					</DisplayScope>
				</div>
			</Tabs.Content>
		{/each}
	</Tabs.Root>
{/snippet}

{#if visible && tabs.length > 0}
	{#if isCard}
		<Card.Root class="flex flex-col h-full min-h-0 min-w-0 rounded-[var(--amcf-radius-card)] py-3 gap-1.5 shadow-sm">
			{#if title}
				<Card.Header class="pb-0 px-3.5">
					<Card.Title class="hmi-card-title">{title}</Card.Title>
					{#if subtitle}
						<Card.Description class="text-[12px]">{subtitle}</Card.Description>
					{/if}
				</Card.Header>
			{/if}
			<Card.Content class="flex-1 min-h-0 overflow-hidden flex flex-col gap-1.5 px-3.5">
				{@render tabsBody()}
			</Card.Content>
		</Card.Root>
	{:else}
		{@render tabsBody()}
	{/if}
{/if}
