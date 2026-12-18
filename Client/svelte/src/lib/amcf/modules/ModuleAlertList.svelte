<script lang="ts">
	import * as Table from '$lib/components/ui/table/index.js';
	import { ScrollArea } from '$lib/components/ui/scroll-area/index.js';
	import { Badge } from '$lib/components/ui/badge/index.js';
	import CircleCheck from '@lucide/svelte/icons/circle-check';
	import CircleX from '@lucide/svelte/icons/circle-x';

	import { useModuleTick } from '$lib/amcf/poll.svelte';

	let { module, app }: { module: any; app: any } = $props();
	const poll = useModuleTick(() => module);

	let visible = $derived.by(() => { poll.v; return module.visible !== false; });
	let entries = $derived.by(() => { poll.v; return [...(module.entries || [])]; });
	let activeCount = $derived(entries.filter((a: any) => a.alertactive).length);
	let warningCount = $derived(entries.filter((a: any) => {
		const l = (a.severity || a.alertlevel || '').toLowerCase();
		return a.alertactive && (l === 'warning' || l === 'warn');
	}).length);
	let errorCount = $derived(entries.filter((a: any) => {
		const l = (a.severity || a.alertlevel || '').toLowerCase();
		return a.alertactive && (l === 'error' || l === 'critical' || l === 'fatal');
	}).length);

	function severityVariant (level: string): 'default' | 'destructive' | 'secondary' | 'outline' {
		const l = (level || '').toLowerCase();
		if (l === 'error' || l === 'critical' || l === 'fatal') return 'destructive';
		if (l === 'warning') return 'default';
		return 'secondary';
	}

	function formatTimestamp (ts: string): string {
		if (!ts) return '';
		try {
			const d = new Date(ts.replace(' UTC', 'Z').replace('Z UTC', 'Z'));
			return d.toLocaleTimeString([], { hour: '2-digit', minute: '2-digit', second: '2-digit' });
		} catch { return ts; }
	}

	function acknowledge (alert: any) {
		if (module.selectevent && app) {
			const formvalues: Record<string, string> = {};
			if (module.selectionvalueuuid)
				formvalues[module.selectionvalueuuid] = alert.alertuuid;
			app.triggerUIEvent(module.selectevent, module.uuid, formvalues);
		}
	}
</script>

{#if visible}
	{@const showHistory = activeCount === 0 && entries.length > 0}
	<div class="w-full flex flex-col overflow-hidden gap-1.5 {activeCount > 0 ? 'min-h-0' : ''}">
		<div class="shrink-0 flex items-center justify-between gap-2 flex-wrap text-[12px]">
			<div class="flex items-center gap-2 flex-wrap">
				{#if activeCount === 0}
					<span class="inline-flex items-center gap-1.5 rounded-md border border-border bg-muted/40 px-2.5 py-1.5 text-muted-foreground">
						<CircleCheck class="h-3.5 w-3.5 text-success" />
						No active alerts
					</span>
				{:else}
					{#if errorCount > 0}
						<span class="inline-flex items-center gap-1 rounded-md border border-destructive/40 bg-destructive/10 px-2.5 py-1.5 text-destructive font-semibold tabular-nums">
							{errorCount} alarm{errorCount === 1 ? '' : 's'}
						</span>
					{/if}
					{#if warningCount > 0}
						<span class="inline-flex items-center gap-1 rounded-md border border-warning/40 bg-warning/10 px-2.5 py-1.5 text-warning font-semibold tabular-nums">
							{warningCount} warning{warningCount === 1 ? '' : 's'}
						</span>
					{/if}
					{#if activeCount > errorCount + warningCount}
						<span class="inline-flex items-center gap-1 rounded-md border border-border bg-muted/40 px-2.5 py-1.5 text-muted-foreground tabular-nums">
							{activeCount} active
						</span>
					{/if}
				{/if}
			</div>
			{#if showHistory}
				<span class="text-[11px] text-muted-foreground tabular-nums">{entries.length} in history</span>
			{/if}
		</div>

		{#if activeCount > 0 || entries.length > 0}
			<div
				class="w-full min-h-0 flex flex-col border rounded-lg overflow-hidden
					{activeCount > 0 ? 'max-h-[min(40vh,18rem)]' : 'max-h-28'}"
			>
				<ScrollArea class="flex-1 min-h-0">
					<Table.Root>
						<Table.Header class="sticky top-0 bg-muted z-10 shadow-sm">
							<Table.Row class="h-8">
								<Table.Head class="text-[11px] font-semibold uppercase tracking-wider w-[90px] px-2 text-foreground">Time</Table.Head>
								<Table.Head class="text-[11px] font-semibold uppercase tracking-wider px-2 text-foreground">Alert</Table.Head>
								<Table.Head class="text-[11px] font-semibold uppercase tracking-wider w-[100px] px-2 text-foreground">Level</Table.Head>
								<Table.Head class="text-[11px] font-semibold uppercase tracking-wider w-[60px] text-center px-2 text-foreground">Active</Table.Head>
							</Table.Row>
						</Table.Header>
						<Table.Body>
							{#each entries as alert, idx (alert.alertuuid || idx)}
								<Table.Row
									class="h-9 hover:bg-muted/50 transition-colors cursor-pointer
										{alert.alertactive ? 'bg-destructive/5' : ''}"
									onclick={() => acknowledge(alert)}
								>
									<Table.Cell class="text-[11px] font-mono py-1 px-2 text-muted-foreground whitespace-nowrap tabular-nums">
										{formatTimestamp(alert.alerttimestamp)}
									</Table.Cell>
									<Table.Cell class="text-[13px] py-1 px-2 min-w-0">
										<div class="truncate" title={alert.alertcaption}>{alert.alertcaption}</div>
										{#if alert.alertcontext}
											<div class="text-[11px] text-muted-foreground truncate" title={alert.alertcontext}>{alert.alertcontext}</div>
										{/if}
									</Table.Cell>
									<Table.Cell class="py-1 px-2">
										<Badge variant={severityVariant(alert.severity || alert.alertlevel)}>
											{alert.severity || alert.alertlevel || 'info'}
										</Badge>
									</Table.Cell>
									<Table.Cell class="text-center py-1 px-2">
										{#if alert.alertactive}
											<CircleX class="h-4 w-4 text-destructive inline-block" />
										{:else}
											<CircleCheck class="h-4 w-4 text-success inline-block" />
										{/if}
									</Table.Cell>
								</Table.Row>
							{/each}
						</Table.Body>
					</Table.Root>
				</ScrollArea>
			</div>
		{/if}
	</div>
{/if}
