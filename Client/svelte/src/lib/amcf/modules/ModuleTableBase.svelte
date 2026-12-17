<script lang="ts">
	import * as Table from '$lib/components/ui/table/index.js';
	import { ScrollArea } from '$lib/components/ui/scroll-area/index.js';
	import type { Snippet } from 'svelte';

	let {
		headers,
		entries,
		rowKey = 'uuid',
		emptyMessage = 'No data available.',
		maxHeight = '400px',
		rowSnippet,
		onRowClick,
	}: {
		headers: { text: string; value: string; width?: string; align?: string }[];
		entries: any[];
		rowKey?: string;
		emptyMessage?: string;
		maxHeight?: string;
		rowSnippet?: Snippet<[any]>;
		onRowClick?: (row: any) => void;
	} = $props();
</script>

<div class="w-full border rounded-lg overflow-hidden min-h-0">
	<ScrollArea class="amcf-card-scroll" style="max-height: {maxHeight}">
		<Table.Root>
			<Table.Header class="sticky top-0 bg-muted z-10">
				<Table.Row class="h-9">
					{#each headers as h}
						<Table.Head
							class="text-[11px] font-semibold uppercase tracking-wider whitespace-nowrap px-2"
							style="{h.width ? `width: ${h.width};` : ''} min-width: 4.5rem; max-width: 28rem;"
						>
							{h.text}
						</Table.Head>
					{/each}
				</Table.Row>
			</Table.Header>
			<Table.Body>
				{#if entries.length === 0}
					<Table.Row>
						<Table.Cell colspan={headers.length} class="text-center py-4 text-muted-foreground text-[13px]">
							{emptyMessage}
						</Table.Cell>
					</Table.Row>
				{:else}
					{#each entries as row, idx (row[rowKey] || idx)}
						{#if rowSnippet}
							{@render rowSnippet(row)}
						{:else}
							<Table.Row
								class="h-10 {onRowClick ? 'cursor-pointer hover:bg-muted/50 transition-colors' : ''}"
								onclick={() => onRowClick?.(row)}
							>
								{#each headers as h}
									<Table.Cell class="text-[13px] py-1.5 px-2 whitespace-nowrap tabular-nums" title={String(row[h.value] ?? '')}>
										{row[h.value] ?? ''}
									</Table.Cell>
								{/each}
							</Table.Row>
						{/if}
					{/each}
				{/if}
			</Table.Body>
		</Table.Root>
	</ScrollArea>
</div>
