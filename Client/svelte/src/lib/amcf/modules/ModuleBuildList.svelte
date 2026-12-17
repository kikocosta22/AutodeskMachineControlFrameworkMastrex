<script lang="ts">
	import * as Table from '$lib/components/ui/table/index.js';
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
	<!-- Scroll only the build list — parent page/viewer owns the rest of the layout. -->
	<div class="w-full flex-1 min-h-0 flex flex-col border rounded-lg overflow-hidden bg-card">
		<ScrollArea class="flex-1 min-h-0">
			<Table.Root>
				<Table.Header class="sticky top-0 bg-muted z-10">
					<Table.Row class="h-9">
						<Table.Head class="text-[11px] font-semibold uppercase tracking-wider w-[52px] px-2"></Table.Head>
						<Table.Head class="text-[11px] font-semibold uppercase tracking-wider px-2">Build</Table.Head>
						<Table.Head class="text-[11px] font-semibold uppercase tracking-wider w-[56px] text-right px-2">Layers</Table.Head>
						<Table.Head class="text-[11px] font-semibold uppercase tracking-wider w-[110px] px-2">Date</Table.Head>
						{#if entrybuttons.length > 0}
							<Table.Head class="text-[11px] font-semibold uppercase tracking-wider w-[160px] px-2">Actions</Table.Head>
						{/if}
					</Table.Row>
				</Table.Header>
				<Table.Body>
					{#if entries.length === 0}
						<Table.Row>
							<Table.Cell colspan={entrybuttons.length > 0 ? 5 : 4} class="text-center py-4 text-muted-foreground text-[13px]">
								{loaded ? 'No builds available.' : (module.loadingtext || 'Loading…')}
							</Table.Cell>
						</Table.Row>
					{:else}
						{#each listPage.rows as build, idx (build.buildUUID || idx)}
						<Table.Row
							class="hover:bg-muted/50 transition-colors cursor-pointer h-10 data-[selected=true]:bg-primary/10 data-[selected=true]:border-l-2 data-[selected=true]:border-l-primary"
							data-selected={build.selected === true || build.isSelected === true ? 'true' : undefined}
							onclick={() => { if (entrybuttons.length > 0) { detailItem = build; } else { selectBuild(build); } }}
						>
								<Table.Cell class="py-1 px-2">
									{#if thumbnailURL(build.buildThumbnail)}
										<img src={thumbnailURL(build.buildThumbnail)} alt="" class="h-8 w-10 object-cover rounded border" />
									{:else}
										<div class="h-8 w-10 bg-muted rounded border flex items-center justify-center">
											<Image class="h-3.5 w-3.5 text-muted-foreground" />
										</div>
									{/if}
								</Table.Cell>
								<Table.Cell class="text-[13px] py-1 px-2 min-w-0 max-w-0">
									<div class="font-medium truncate" title={build.buildName}>{build.buildName}</div>
									<div class="text-[11px] text-muted-foreground truncate" title={build.buildUser}>{build.buildUser}</div>
								</Table.Cell>
								<Table.Cell class="text-[13px] text-right py-1 px-2 tabular-nums">{build.buildLayers}</Table.Cell>
								<Table.Cell class="text-[11px] text-muted-foreground py-1 px-2 whitespace-nowrap">{formatDate(build.buildTimestamp)}</Table.Cell>
								{#if entrybuttons.length > 0}
									<Table.Cell class="py-1 px-2">
										<div class="flex gap-1 flex-wrap">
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
									</Table.Cell>
								{/if}
							</Table.Row>
						{/each}
					{/if}
				</Table.Body>
			</Table.Root>
		</ScrollArea>
		<ListPager {listPage} onPageChange={(page) => { pageNumber = page; }} />
	</div>

	<!-- Detail dialog -->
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
					<span class="text-muted-foreground">Name</span><span>{detailItem.buildName}</span>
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
