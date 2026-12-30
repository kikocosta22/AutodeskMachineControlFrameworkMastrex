export type MaterialInfo = {
	densityGPerCm3: number;
	usdPerLb: number;
};

export const MATERIALS = new Map<string, MaterialInfo>([
	['17-4PH', { densityGPerCm3: 7.75, usdPerLb: 9 }],
	['316L', { densityGPerCm3: 8.0, usdPerLb: 10 }],
	['AlSi10Mg', { densityGPerCm3: 2.67, usdPerLb: 24 }],
	['Aluminum 6061', { densityGPerCm3: 2.70, usdPerLb: 49 }],
	['18Ni300 / Maraging 300', { densityGPerCm3: 8.0, usdPerLb: 45 }],
	['H13', { densityGPerCm3: 7.8, usdPerLb: 29 }],
	['GRCop-42', { densityGPerCm3: 8.79, usdPerLb: 109 }],
	['CoCr / CoCrMo', { densityGPerCm3: 8.47, usdPerLb: 67 }],
	['Ti-6Al-4V Grade 5', { densityGPerCm3: 4.43, usdPerLb: 82 }],
	['Ti-6Al-4V ELI Grade 23', { densityGPerCm3: 4.43, usdPerLb: 99 }],
	['Inconel 718', { densityGPerCm3: 8.19, usdPerLb: 36 }],
	['Inconel 625', { densityGPerCm3: 8.44, usdPerLb: 36 }]
]);

const GRAMS_PER_POUND = 453.59237;
const M2_DEFAULTS = { marginMm: 0.03, poslimitMm: 107, neglimitMm: -3, powderDownOffsetMm: 3 };
const M3_DEFAULTS = { poslimitMm: 113, neglimitMm: -3 };

export type MachineLimits = {
	marginMm: number;
	poslimitMm: number;
	neglimitMm: number;
	positionMm: number | null;
	live: boolean;
	m3PoslimitMm: number;
	m3NeglimitMm: number;
	m3PositionMm: number | null;
	m3Live: boolean;
};

export type LayerGeometry = {
	emptyLayers: number[];
	partVolumeMm3: number | null;
	supportVolumeMm3: number | null;
	scanSeconds: number | null;
	volumeBasis: string;
};

export function matchMaterial (name: string) {
	const text = String(name || '').trim();
	if (!text) return '';
	if (MATERIALS.has(text)) return text;
	const lower = text.toLowerCase();
	for (const key of MATERIALS.keys()) {
		if (key.toLowerCase() === lower) return key;
	}
	if (/17-4/.test(lower)) return '17-4PH';
	if (/316/.test(lower)) return '316L';
	if (/alsi10/.test(lower)) return 'AlSi10Mg';
	if (/6061/.test(lower)) return 'Aluminum 6061';
	if (/maraging|18ni300/.test(lower)) return '18Ni300 / Maraging 300';
	if (/\bh13\b/.test(lower)) return 'H13';
	if (/grcop/.test(lower)) return 'GRCop-42';
	if (/cocr/.test(lower)) return 'CoCr / CoCrMo';
	if (/grade\s*23|eli/.test(lower)) return 'Ti-6Al-4V ELI Grade 23';
	if (/ti-?6al-?4v|grade\s*5/.test(lower)) return 'Ti-6Al-4V Grade 5';
	if (/718/.test(lower)) return 'Inconel 718';
	if (/625/.test(lower)) return 'Inconel 625';
	for (const key of MATERIALS.keys()) {
		if (lower.includes(key.toLowerCase()) || key.toLowerCase().includes(lower)) return key;
	}
	return '';
}

export function defaultMachineLimits (): MachineLimits {
	return {
		marginMm: M2_DEFAULTS.marginMm,
		poslimitMm: M2_DEFAULTS.poslimitMm,
		neglimitMm: M2_DEFAULTS.neglimitMm,
		positionMm: null,
		live: false,
		m3PoslimitMm: M3_DEFAULTS.poslimitMm,
		m3NeglimitMm: M3_DEFAULTS.neglimitMm,
		m3PositionMm: null,
		m3Live: false
	};
}

export function powderNecessity (layers: number, layerHeight: number, machine: MachineLimits) {
	const needed = Number.isFinite(layers) && Number.isFinite(layerHeight) && layerHeight > 0
		? (machine.marginMm + layerHeight) * layers
		: null;
	const liveTravel = machine.poslimitMm - machine.neglimitMm;
	const usable = machine.live && machine.poslimitMm > 0 && liveTravel > 0;
	const poslimitMm = usable ? machine.poslimitMm : M2_DEFAULTS.poslimitMm;
	const neglimitMm = usable ? machine.neglimitMm : M2_DEFAULTS.neglimitMm;
	const travel = poslimitMm - neglimitMm;
	const rest = neglimitMm + M2_DEFAULTS.powderDownOffsetMm;
	const positionMm = usable && Number.isFinite(machine.positionMm as number) ? Number(machine.positionMm) : null;
	const available = positionMm !== null
		? Math.max(0, poslimitMm - positionMm)
		: Math.max(0, poslimitMm - rest);
	return {
		needed,
		available,
		travel,
		short: needed !== null && available + 1e-9 < needed,
		exceedsTravel: needed !== null && needed > travel + 1e-9
	};
}

export function buildHeightCheck (layers: number, layerHeight: number, machine: MachineLimits) {
	const height = Number.isFinite(layers) && Number.isFinite(layerHeight) && layerHeight > 0
		? layers * layerHeight
		: null;
	const liveTravel = machine.m3PoslimitMm - machine.m3NeglimitMm;
	const usable = machine.m3Live && liveTravel > 0;
	const poslimitMm = usable ? machine.m3PoslimitMm : M3_DEFAULTS.poslimitMm;
	const neglimitMm = usable ? machine.m3NeglimitMm : M3_DEFAULTS.neglimitMm;
	const travel = poslimitMm - neglimitMm;
	const possible = height !== null && Number.isFinite(travel) ? height <= travel + 1e-9 : null;
	return { height, travel, possible, poslimitMm, neglimitMm };
}

export function formatLayerRanges (layers: number[]) {
	if (!layers.length) return '';
	const sorted = [...layers].sort((a, b) => a - b);
	const ranges: string[] = [];
	let start = sorted[0];
	let prev = sorted[0];
	for (let i = 1; i <= sorted.length; i++) {
		const value = sorted[i];
		if (value === prev + 1) {
			prev = value;
			continue;
		}
		ranges.push(start === prev ? String(start) : `${start}–${prev}`);
		start = prev = value;
	}
	return ranges.join(', ');
}

function pointXY (point: any) {
	const x = Number(point?.x ?? point?.[0]);
	const y = Number(point?.y ?? point?.[1]);
	return Number.isFinite(x) && Number.isFinite(y) ? { x, y } : null;
}

function loopArea (points: any[]) {
	if (!Array.isArray(points) || points.length < 3) return 0;
	let area = 0;
	for (let i = 0; i < points.length; i++) {
		const a = pointXY(points[i]);
		const b = pointXY(points[(i + 1) % points.length]);
		if (!a || !b) continue;
		area += a.x * b.y - b.x * a.y;
	}
	return area / 2;
}

function segmentLength (segment: any) {
	const points = Array.isArray(segment?.points) ? segment.points : [];
	if (segment?.type === 'hatch') {
		let length = 0;
		for (let i = 0; i + 1 < points.length; i += 2) {
			const a = pointXY(points[i]);
			const b = pointXY(points[i + 1]);
			if (!a || !b) continue;
			length += Math.hypot(b.x - a.x, b.y - a.y);
		}
		return length;
	}
	let length = 0;
	for (let i = 1; i < points.length; i++) {
		const a = pointXY(points[i - 1]);
		const b = pointXY(points[i]);
		if (!a || !b) continue;
		length += Math.hypot(b.x - a.x, b.y - a.y);
	}
	return length;
}

function isSupport (segment: any) {
	return /support/i.test(String(segment?.profilename || segment?.type || ''));
}

function isClosedContour (segment: any) {
	if (segment?.type === 'loop') return true;
	if (segment?.type !== 'polyline') return false;
	const points = Array.isArray(segment?.points) ? segment.points : [];
	if (points.length < 3) return false;
	const first = pointXY(points[0]);
	const last = pointXY(points[points.length - 1]);
	if (!first || !last) return false;
	return Math.hypot(first.x - last.x, first.y - last.y) <= 1e-6;
}

export function layerIsEmpty (segments: any) {
	if (!Array.isArray(segments) || segments.length === 0) return true;
	return segments.every((segment) => !Array.isArray(segment?.points) || segment.points.length === 0);
}

export function accumulateLayerGeometry (segments: any[], thickness: number, totals: {
	partArea: number;
	supportArea: number;
	scanSeconds: number;
	hasLoops: boolean;
}) {
	if (!Array.isArray(segments) || thickness <= 0) return;
	for (const segment of segments) {
		const speed = Number(segment?.laserspeed);
		const length = segmentLength(segment);
		if (length > 0)
			totals.scanSeconds += length / (speed > 0 ? speed : 1000);
		if (isClosedContour(segment)) {
			totals.hasLoops = true;
			const area = Math.abs(loopArea(segment.points || []));
			if (isSupport(segment)) totals.supportArea += area;
			else totals.partArea += area;
		}
	}
}

export function finishLayerGeometry (emptyLayers: number[], thickness: number, totals: {
	partArea: number;
	supportArea: number;
	scanSeconds: number;
	hasLoops: boolean;
}): LayerGeometry {
	if (!totals.hasLoops) {
		return {
			emptyLayers,
			partVolumeMm3: null,
			supportVolumeMm3: null,
			scanSeconds: totals.scanSeconds > 0 ? totals.scanSeconds : null,
			volumeBasis: 'This 3MF has scan paths without closed contours, so solid volume is unavailable.'
		};
	}
	return {
		emptyLayers,
		partVolumeMm3: totals.partArea * thickness,
		supportVolumeMm3: totals.supportArea * thickness,
		scanSeconds: totals.scanSeconds > 0 ? totals.scanSeconds : null,
		volumeBasis: 'Closed 3MF contours multiplied by layer thickness.'
	};
}

export function calculateNativeReport (geometry: LayerGeometry, material: string) {
	const alloy = MATERIALS.get(material);
	const density = alloy?.densityGPerCm3 ?? null;
	const part = geometry.partVolumeMm3;
	const support = geometry.supportVolumeMm3;
	const weight = part !== null && density !== null ? part / 1000 * density : null;
	const supportMass = support !== null && density !== null ? support / 1000 * density : null;
	const powderGrams = weight !== null && supportMass !== null ? weight + supportMass : weight;
	const cost = (grams: number | null) => alloy && grams !== null ? grams / GRAMS_PER_POUND * alloy.usdPerLb : null;
	return {
		density,
		weight,
		partCost: cost(weight),
		supportCost: cost(supportMass),
		totalPrintCost: cost(powderGrams),
		unitPrice: alloy?.usdPerLb ?? null
	};
}

export function formatAmount (value: number | null, digits = 5) {
	if (value === null || !Number.isFinite(value)) return '—';
	return new Intl.NumberFormat(undefined, { maximumSignificantDigits: digits }).format(value);
}

export function formatCost (value: number | null) {
	if (value === null || !Number.isFinite(value)) return '—';
	if (value > 0 && value < 0.01) return '< $0.01';
	return new Intl.NumberFormat('en-US', { style: 'currency', currency: 'USD' }).format(value);
}

export function formatDuration (seconds: number | null) {
	if (seconds === null || !Number.isFinite(seconds) || seconds < 0) return 'Unavailable';
	if (seconds > 0 && seconds < 1) return '< 1 s';
	const total = Math.round(seconds);
	return [Math.floor(total / 3600), Math.floor(total / 60) % 60, total % 60]
		.map((value) => String(value).padStart(2, '0')).join(':');
}
