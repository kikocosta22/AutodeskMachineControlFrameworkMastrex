<script lang="ts">
	import { setContext } from 'svelte';
	import ModuleFactory from './ModuleFactory.svelte';

	let { module, app, fill = false }: { module: any; app: any; fill?: boolean } = $props();

	// Getter keeps the fill flag live for nested status lists and button groups.
	setContext('amcfFill', () => fill);
</script>

<ModuleFactory {module} {app} />
