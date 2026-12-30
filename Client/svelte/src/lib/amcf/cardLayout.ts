/** Modules that should consume leftover card height instead of sitting at the top. */
export const FILL_MODULE_TYPES = new Set([
	'image',
	'buildlist',
	'partlist',
	'logs',
	'parameterlist',
	'layerview',
	'executionlist',
	'configurationlist',
	'glscene',
	'videostream',
	'graphic',
	'chart',
	'alertlist',
]);

const NESTED_FILL_TYPES = new Set(['buildlist', 'partlist']);

function holdsNestedList(child: any): boolean {
	return child?.type === 'content' && (child.modules || []).some((m: any) => NESTED_FILL_TYPES.has(m?.type));
}

/**
 * Scrollable cards grow with their content so a tab pane can scroll them. A grid cell clips
 * instead, so a grid card hosting nested lists (the 3MF viewer) stays bounded to its cell.
 */
export function cardGrowsWithContent(module: any, wantsScroll: boolean): boolean {
	if (!wantsScroll) return false;
	return !(Number(module?.columnstart) > 0 && (module.modules || []).some(holdsNestedList));
}

const LIST_CARD_TYPES = new Set(['statuslist', 'statusbanner']);
const ACTION_CARD_TYPES = new Set(['buttongroup', 'statusbanner']);

export function orderedCardModules(modules: any[]): any[] {
	const uploads = modules.filter((m) => m?.type === 'upload');
	if (uploads.length === 0) return modules;
	return [...uploads, ...modules.filter((m) => m?.type !== 'upload')];
}

export function cardFillsStatusLists(modules: any[]): boolean {
	const visibleBanner = modules.some((m) => m?.type === 'statusbanner' && m.visible !== false);
	return modules.length > 0
		&& modules.every((m) => LIST_CARD_TYPES.has(m?.type))
		&& modules.some((m) => m?.type === 'statuslist')
		&& !visibleBanner;
}

export function cardFillsButtons(modules: any[]): boolean {
	if (!modules.length || !modules.every((m) => ACTION_CARD_TYPES.has(m?.type)))
		return false;
	const groups = modules.filter((m) => m?.type === 'buttongroup');
	if (groups.length >= 2) return true;
	if (groups.length === 1) {
		const buttons = (groups[0].buttons || []).filter((btn: any) => btn?.visible !== false && btn?.kind !== 'spring' && btn?.kind !== 'spacer');
		return buttons.length >= 4;
	}
	return false;
}

export type CardChildLayout = 'grow' | 'cta' | 'shrink';

export function cardChildLayout(child: any, modules: any[]): CardChildLayout {
	if (!child) return 'shrink';
	if (FILL_MODULE_TYPES.has(child.type)) return 'grow';
	// A nested group holding a list needs the leftover height so the list scrolls itself.
	if (holdsNestedList(child)) return 'grow';
	if (child.type === 'statuslist' && cardFillsStatusLists(modules)) return 'grow';
	if (child.type === 'buttongroup' && cardFillsButtons(modules)) {
		const groups = modules.filter((m) => m?.type === 'buttongroup');
		if (groups.length > 1 && groups[groups.length - 1] === child) return 'cta';
		return 'grow';
	}
	return 'shrink';
}

export function cardHasInternalFill(modules: any[]): boolean {
	return modules.some((child) => cardChildLayout(child, modules) === 'grow');
}
