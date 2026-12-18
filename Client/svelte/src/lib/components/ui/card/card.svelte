<script lang="ts">
	import type { HTMLAttributes } from "svelte/elements";
	import { cn, type WithElementRef } from "$lib/utils.js";

	let {
		ref = $bindable(null),
		class: className,
		children,
		...restProps
	}: WithElementRef<HTMLAttributes<HTMLDivElement>> = $props();
</script>

<div
	bind:this={ref}
	data-slot="card"
	class={cn(
		"bg-card text-card-foreground flex flex-col gap-1.5 rounded-[var(--amcf-radius-card,10px)] border py-2 shadow-sm min-h-0 min-w-0 overflow-hidden",
		className
	)}
	{...restProps}
>
	{@render children?.()}
</div>
