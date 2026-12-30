import { describe, it } from 'node:test';
import assert from 'node:assert/strict';
import {
	cardChildLayout,
	cardFillsButtons,
	cardFillsStatusLists,
	cardGrowsWithContent,
	orderedCardModules,
} from './cardLayout.ts';
import { jobProgressPercent } from './jobProgress.ts';

/**
 * Layout contract helpers — keep page vs card scroll mutually exclusive
 * for operational full-page grids (HMI scroll strategy).
 */
export function pageWorkspaceOverflow(fillsPage: boolean): string {
	return fillsPage ? 'overflow-hidden' : 'overflow-y-auto overflow-x-hidden amcf-page-scroll';
}

export function gridCellOverflow(scrollbars: boolean): { overflowX: string; overflowY: string } {
	return {
		overflowX: 'hidden',
		overflowY: scrollbars ? 'auto' : 'hidden',
	};
}

export function isWrapDistribution(distribution: string): boolean {
	return distribution === 'wrap' || distribution === 'wrapping';
}

describe('HMI layout scroll contract', () => {
	it('full-page grids do not page-scroll', () => {
		assert.equal(pageWorkspaceOverflow(true), 'overflow-hidden');
	});

	it('stacked modules may page-scroll vertically only', () => {
		assert.match(pageWorkspaceOverflow(false), /overflow-y-auto/);
		assert.match(pageWorkspaceOverflow(false), /overflow-x-hidden/);
		assert.match(pageWorkspaceOverflow(false), /amcf-page-scroll/);
	});

	it('grid cells never enable horizontal scroll', () => {
		assert.equal(gridCellOverflow(true).overflowX, 'hidden');
		assert.equal(gridCellOverflow(false).overflowX, 'hidden');
		assert.equal(gridCellOverflow(true).overflowY, 'auto');
		assert.equal(gridCellOverflow(false).overflowY, 'hidden');
	});

	it('recognizes wrap button distributions', () => {
		assert.equal(isWrapDistribution('wrap'), true);
		assert.equal(isWrapDistribution('wrapping'), true);
		assert.equal(isWrapDistribution('equal'), false);
	});
});

describe('Home and Library card fill contract', () => {
	it('pins upload modules above the build list', () => {
		const ordered = orderedCardModules([
			{ type: 'buildlist', uuid: 'list' },
			{ type: 'upload', uuid: 'up' },
		]);
		assert.deepEqual(ordered.map((m) => m.type), ['upload', 'buildlist']);
	});

	it('lets a status-only card fill its list', () => {
		const modules = [{ type: 'statuslist' }, { type: 'statusbanner', visible: false }];
		assert.equal(cardFillsStatusLists(modules), true);
		assert.equal(cardChildLayout(modules[0], modules), 'grow');
	});

	it('keeps status rows compact while a warning banner is visible', () => {
		const modules = [{ type: 'statuslist' }, { type: 'statusbanner', visible: true }];
		assert.equal(cardFillsStatusLists(modules), false);
		assert.equal(cardChildLayout(modules[0], modules), 'shrink');
	});

	it('grows Home control tiles and keeps the Print action as a footer', () => {
		const modules = [
			{ type: 'buttongroup', buttons: [{}, {}, {}, {}] },
			{ type: 'buttongroup', buttons: [{ variant: 'hero' }] },
		];
		assert.equal(cardFillsButtons(modules), true);
		assert.equal(cardChildLayout(modules[0], modules), 'grow');
		assert.equal(cardChildLayout(modules[1], modules), 'cta');
	});

	it('does not stretch a single short action row', () => {
		const modules = [
			{ type: 'statusbanner' },
			{ type: 'buttongroup', buttons: [{}] },
		];
		assert.equal(cardFillsButtons(modules), false);
		assert.equal(cardChildLayout(modules[1], modules), 'shrink');
	});

	it('bounds a grid card with nested lists but lets tab cards grow', () => {
		const modules = [{ type: 'content', modules: [{ type: 'buildlist' }] }];
		assert.equal(cardGrowsWithContent({ columnstart: 2, modules }, true), false);
		assert.equal(cardGrowsWithContent({ modules }, true), true);
		assert.equal(cardGrowsWithContent({ columnstart: 1, modules: [{ type: 'form' }] }, true), true);
		assert.equal(cardGrowsWithContent({}, false), false);
	});

	it('gives nested list groups the leftover height', () => {
		const select = { type: 'content', modules: [{ type: 'upload' }, { type: 'buildlist' }] };
		const details = { type: 'content', modules: [{ type: 'partlist' }] };
		const actions = { type: 'content', modules: [{ type: 'buttongroup' }] };
		const modules = [select, details, actions];
		assert.equal(cardChildLayout(select, modules), 'grow');
		assert.equal(cardChildLayout(details, modules), 'grow');
		assert.equal(cardChildLayout(actions, modules), 'shrink');
	});

	it('clamps job progress to a 0-100 ring', () => {
		assert.equal(jobProgressPercent('42'), 42);
		assert.equal(jobProgressPercent('140'), 100);
		assert.equal(jobProgressPercent(''), 0);
		assert.equal(jobProgressPercent('nope'), 0);
	});
});
