export type StatusClass = 'ok' | 'warn' | 'alarm' | 'unknown'

export function statusClass(status: string | null | undefined): StatusClass {
  switch (status) {
    case 'OK':
      return 'ok'
    case 'WARN':
      return 'warn'
    case 'ALARM':
      return 'alarm'
    default:
      return 'unknown'
  }
}

export function statusLabel(status: string | null | undefined): string {
  return statusClass(status) === 'unknown' ? 'Unknown' : (status as string)
}

/** Feature index i (0..15) maps to the i-th harmonic of 50 Hz. */
export function harmonicLabel(i: number): string {
  return `${50 * (i + 1)} Hz`
}

export function fmtScore(score: number): string {
  return `${score.toFixed(1)}σ`
}

export function fmtTime(epochSeconds: number): string {
  return new Date(epochSeconds * 1000).toLocaleTimeString([], { hour12: false })
}
