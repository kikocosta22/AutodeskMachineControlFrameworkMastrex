<script lang="ts">
	import * as Dialog from '$lib/components/ui/dialog/index.js';
	import { ScrollArea } from '$lib/components/ui/scroll-area/index.js';
	import { Button } from '$lib/components/ui/button/index.js';
	import Image from '@lucide/svelte/icons/image';

	import { useModuleTick } from '$lib/amcf/poll.svelte';
	import { paginate } from '$lib/amcf/paging';
	import ListPager from '$lib/amcf/ListPager.svelte';
	import { triggerSelectEvent, triggerButtonEvent } from '@core/modules/AMCModule_TableUtils.js';

	let { module, app }: { module: any; app: any } = $props();
	const poll = useModuleTick(() => module);

	let visible = $derived.by(() => { poll.v; return module.visible !== false; });
	let entries = $derived.by(() => { poll.v; return [...(module.entries || [])]; });
	let entrybuttons = $derived.by(() => { poll.v; return [...(module.entrybuttons || [])]; });
	let loaded = $derived.by(() => { poll.v; return module.loaded === true; });
	let entriesPerPage = $derived.by(() => { poll.v; return module.entriesperpage; });
	let pageNumber = $state(1);
	let listPage = $derived(paginate(entries, pageNumber, entriesPerPage));
	let detailItem: any = $state(null);

	const nullUUID = '00000000-0000-0000-0000-000000000000';

	function thumbnailURL (uuid: string): string {
		if (!uuid || uuid === nullUUID || !app) return '';
		return app.getImageURL(uuid);
	}

	function formatDate (ts: string): string {
		if (!ts) return '';
		try {
			const d = new Date(ts.replace(' UTC', 'Z').replace('Z UTC', 'Z'));
			return d.toLocaleString([], { dateStyle: 'short', timeStyle: 'short' });
		} catch { return ts; }
	}

	function selectBuild (build: any) {
		triggerSelectEvent(app, module, build.buildUUID);
	}

	function triggerButton (btn: any, build: any) {
		triggerButtonEvent(app, module, btn, build.buildUUID);
	}
</script>

{#if visible}
	<!-- Filename-first rows: no separate date column that clips in a narrow library pane. -->
	<div class="w-full h-full flex-1 min-h-0 flex flex-col border rounded-[12px] overflow-hidden bg-card min-w-0">
		<ScrollArea class="flex-1 min-h-0" type="auto">
			{#if entries.length === 0}
				<div class="text-center py-6 text-muted-foreground text-[13px] px-3">
					{loaded ? 'No builds available.' : (module.loadingtext || 'Loading…')}
				</div>
			{:else}
				<ul class="divide-y divide-border">
					{#each listPage.rows as build, idx (build.buildUUID || idx)}
						<li>
							<button
								type="button"
								class="w-full flex items-start gap-2 px-2.5 py-2 text-left hover:bg-muted/50 transition-colors
									data-[selected=true]:bg-primary/10 data-[selected=true]:border-l-2 data-[selected=true]:border-l-primary"
								data-selected={build.selected === true || build.isSelected === true ? 'true' : undefined}
								title={build.buildName}
								onclick={() => { if (entrybuttons.length > 0) { detailItem = build; } else { selectBuild(build); } }}
							>
								{#if thumbnailURL(build.buildThumbnail)}
									<img src={thumbnailURL(build.buildThumbnail)} alt="" class="h-7 w-7 object-cover rounded border shrink-0 mt-0.5" />
								{:else}
									<div class="h-7 w-7 bg-muted rounded border flex items-center justify-center shrink-0 mt-0.5">
										<Image class="h-3.5 w-3.5 text-muted-foreground" />
									</div>
								{/if}
								<div class="min-w-0 flex-1">
									<div class="text-[13px] font-medium truncate leading-snug">{build.buildName}</div>
									<div class="text-[11px] text-muted-foreground truncate leading-snug mt-0.5">
										<span class="tabular-nums">{build.buildLayers ?? '—'} layers</span>
										<span class="mx-1 opacity-50">·</span>
										<span class="truncate">{build.buildUser || '—'}</span>
										<span class="mx-1 opacity-50">·</span>
										<span class="whitespace-nowrap">{formatDate(build.buildTimestamp)}</span>
									</div>
									{#if entrybuttons.length > 0}
										<div class="flex gap-1 flex-wrap mt-1.5">
											{#each entrybuttons as btn (btn.uuid)}
												<Button
													variant="outline"
													size="sm"
													class="h-7 text-[11px] px-2"
													onclick={(e: MouseEvent) => { e.stopPropagation(); triggerButton(btn, build); }}
												>
													{btn.caption}
												</Button>
											{/each}
										</div>
									{/if}
								</div>
							</button>
						</li>
					{/each}
				</ul>
			{/if}
		</ScrollArea>
		<ListPager {listPage} onPageChange={(page) => { pageNumber = page; }} />
	</div>

	<Dialog.Root open={!!detailItem} onOpenChange={(v) => { if (!v) detailItem = null; }}>
		<Dialog.Content class="sm:max-w-[500px]">
			<Dialog.Header>
				<Dialog.Title>{detailItem?.buildName || 'Build Details'}</Dialog.Title>
				<Dialog.Description>Build file details and actions</Dialog.Description>
			</Dialog.Header>
			{#if detailItem}
				<div class="grid grid-cols-[100px_1fr] gap-y-2 gap-x-4 text-sm mt-2">
					{#if thumbnailURL(detailItem.buildThumbnail)}
						<div class="col-span-2 flex justify-center mb-2">
							<img src={thumbnailURL(detailItem.buildThumbnail)} alt="" class="max-h-40 object-contain rounded border" />
						</div>
					{/if}
					<span class="text-muted-foreground">Name</span><span class="break-all">{detailItem.buildName}</span>
					<span class="text-muted-foreground">Layers</span><span>{detailItem.buildLayers}</span>
					<span class="text-muted-foreground">User</span><span>{detailItem.buildUser}</span>
					<span class="text-muted-foreground">Date</span><span>{formatDate(detailItem.buildTimestamp)}</span>
					<span class="text-muted-foreground">Executions</span><span>{detailItem.buildExecutionCount}</span>
					<span class="text-muted-foreground">UUID</span><span class="text-xs font-mono break-all">{detailItem.buildUUID}</span>
				</div>
			{/if}
			<Dialog.Footer class="mt-4">
				<Button variant="outline" onclick={() => { detailItem = null; }}>Close</Button>
				{#each entrybuttons as btn (btn.uuid)}
					{#if btn.selectevent}
						<Button onclick={() => { triggerButton(btn, detailItem); detailItem = null; }}>
							{btn.caption}
						</Button>
					{/if}
				{/each}
			</Dialog.Footer>
		</Dialog.Content>
	</Dialog.Root>
{/if}
