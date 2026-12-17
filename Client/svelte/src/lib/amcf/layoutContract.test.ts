import { describe, it } from 'node:test';
import assert from 'node:assert/strict';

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
