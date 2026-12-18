<script lang="ts">
	import * as Table from '$lib/components/ui/table/index.js';
	import { ScrollArea } from '$lib/components/ui/scroll-area/index.js';
	import { Badge } from '$lib/components/ui/badge/index.js';
	import Box from '@lucide/svelte/icons/box';
	import Ban from '@lucide/svelte/icons/ban';
	import Image from '@lucide/svelte/icons/image';

	import { useModuleTick } from '$lib/amcf/poll.svelte';

	let { module, app }: { module: any; app: any } = $props();
	const poll = useModuleTick(() => module);

	const nullUUID = '00000000-0000-0000-0000-000000000000';

	// The build details are fetched by the model class (AMCModule_PartList.js) whenever the
	// selected build changes, so this component only renders what the model exposes.
	let visible = $derived.by(() => { poll.v; return module.visible !== false; });
	let loadingtext = $derived.by(() => { poll.v; return module.loadingtext || 'Loading build details...'; });
	let showdetails = $derived.by(() => { poll.v; return module.showdetails !== false; });
	let loading = $derived.by(() => { poll.v; return module.loading === true; });
	let errorMessage = $derived.by(() => { poll.v; return module.errorMessage || ''; });
	let details = $derived.by(() => { poll.v; return module.details || null; });
	let parts = $derived.by(() => { poll.v; return [...(module.parts || [])]; });
	let selectevent = $derived.by(() => { poll.v; return module.selectevent || ''; });
	let builduuid = $derived.by(() => { poll.v; return module.builduuid || ''; });

	// Remembered per build, so a newly selected build starts without a selected part.
	let selection = $state<{ build: string; part: string }>({ build: '', part: '' });
	let selectedPartUUID = $derived(selection.build === builduuid ? selection.part : '');

	// Clicking the selected row again deselects it and sends the null UUID.
	function selectPart(part: any) {
		if (!selectevent || !app || !part?.uuid) return;
		const deselect = part.uuid === selectedPartUUID;
		selection = { build: builduuid, part: deselect ? '' : part.uuid };

		const formvalues: Record<string, string> = {};
		if (module.selectionvalueuuid)
			formvalues[module.selectionvalueuuid] = deselect ? nullUUID : part.uuid;
		app.triggerUIEvent(selectevent, module.uuid, formvalues);
	}

	function onPartKeyDown(event: KeyboardEvent, part: any) {
		if (event.key === 'Enter' || event.key === ' ') {
			event.preventDefault();
			selectPart(part);
		}
	}

	function formatBytes(bytes: number | undefined): string {
		if (!bytes || bytes <= 0) return '—';
		if (bytes >= 1048576) return (bytes / 1048576).toFixed(1) + ' MB';
		if (bytes >= 1024) return (bytes / 1024).toFixed(1) + ' KB';
		return bytes + ' B';
	}

	function layerThickness(d: any): string {
		if (!d) return '—';
		if (d.variablelayers) return 'Variable';
		if (typeof d.globallayerthickness === 'number' && d.globallayerthickness > 0)
			return d.globallayerthickness.toFixed(3) + ' mm';
		return '—';
	}

	function thumbnailURL(uuid: string | undefined): string {
		if (!uuid || uuid === nullUUID || !app) return '';
		return app.getImageURL(uuid);
	}
</script>

{#if visible}
	<!-- overflow-hidden is required so the details header cannot paint over siblings
	     (atmosphere switch / execution buttons) in the Library side panel. -->
	<div class="flex flex-col gap-2 w-full flex-1 min-h-0 overflow-hidden">
		{#if loading && !details}
			<p class="text-[13px] text-muted-foreground shrink-0">{loadingtext}</p>
		{:else if errorMessage}
			<p class="text-[13px] text-destructive shrink-0">{errorMessage}</p>
		{:else if !details}
			<p class="text-[13px] text-muted-foreground shrink-0">No build selected.</p>
		{:else}
			{#if showdetails}
			<div class="flex gap-2 shrink-0 min-w-0">
				{#if thumbnailURL(details.thumbnail)}
					<img
						src={thumbnailURL(details.thumbnail)}
						alt=""
						class="h-14 w-18 object-cover rounded border shrink-0"
					/>
				{:else}
					<div class="h-14 w-18 bg-muted rounded border flex items-center justify-center shrink-0">
						<Image class="h-5 w-5 text-muted-foreground" />
					</div>
				{/if}
				<dl class="grid grid-cols-[auto_minmax(0,1fr)] gap-x-2 gap-y-0.5 text-[12px] content-start min-w-0 flex-1">
					<dt class="text-muted-foreground">Name</dt>
					<dd class="font-medium truncate" title={details.name || ''}>{details.name || '—'}</dd>
					<dt class="text-muted-foreground">Layers</dt>
					<dd class="tabular-nums">{details.layercount ?? '—'}</dd>
					<dt class="text-muted-foreground">Thickness</dt>
					<dd class="tabular-nums truncate">{layerThickness(details)}</dd>
					<dt class="text-muted-foreground">Size</dt>
					<dd class="tabular-nums">{formatBytes(details.size)}</dd>
				</dl>
			</div>
			{/if}

			<div class="shrink-0 text-[11px] font-semibold uppercase tracking-wider text-muted-foreground">
				Parts ({parts.length})
			</div>
			<div class="w-full flex-1 min-h-0 flex flex-col border rounded-lg overflow-hidden bg-card">
				<ScrollArea class="flex-1 min-h-0">
					<Table.Root>
						<Table.Header class="sticky top-0 bg-muted z-10">
							<Table.Row class="h-8">
								<Table.Head class="text-[11px] font-semibold uppercase tracking-wider w-[32px] px-2"></Table.Head>
								<Table.Head class="text-[11px] font-semibold uppercase tracking-wider px-2">Part name</Table.Head>
								<Table.Head class="text-[11px] font-semibold uppercase tracking-wider w-[100px] px-2">Part #</Table.Head>
							</Table.Row>
						</Table.Header>
						<Table.Body>
							{#if parts.length === 0}
								<Table.Row>
									<Table.Cell colspan={3} class="text-center py-3 text-muted-foreground text-[12px]">
										No parts in this build.
									</Table.Cell>
								</Table.Row>
							{:else}
								{#each parts as part, idx (part.uuid || idx)}
									<Table.Row
										class="h-9 {selectevent ? 'cursor-pointer hover:bg-muted/50' : ''}"
										data-state={part.uuid && part.uuid === selectedPartUUID ? 'selected' : undefined}
										aria-selected={selectevent ? part.uuid === selectedPartUUID : undefined}
										tabindex={selectevent ? 0 : undefined}
										onclick={() => selectPart(part)}
										onkeydown={(event: KeyboardEvent) => onPartKeyDown(event, part)}
									>
										<Table.Cell class="py-1 px-2">
											{#if part.disabled}
												<Ban class="h-3.5 w-3.5 text-destructive" />
											{:else}
												<Box class="h-3.5 w-3.5 text-muted-foreground" />
											{/if}
										</Table.Cell>
										<Table.Cell class="text-[12px] py-1 px-2 font-medium min-w-0">
											<span class="truncate block {part.disabled ? 'text-muted-foreground line-through' : ''}" title={part.name || ''}>{part.name || '—'}</span>
											{#if part.disabled}
												<Badge variant="destructive" class="ml-1 text-[10px] px-1 py-0 uppercase">Disabled</Badge>
											{/if}
										</Table.Cell>
										<Table.Cell class="text-[12px] py-1 px-2 text-muted-foreground tabular-nums truncate">{part.partnumber || '—'}</Table.Cell>
									</Table.Row>
								{/each}
							{/if}
						</Table.Body>
					</Table.Root>
				</ScrollArea>
			</div>
		{/if}
	</div>
{/if}
