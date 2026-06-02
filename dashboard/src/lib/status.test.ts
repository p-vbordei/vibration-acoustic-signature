import { describe, it, expect } from 'vitest'
import { statusClass, statusLabel, harmonicLabel, fmtScore, fmtTime } from './status'

describe('statusClass', () => {
  it('maps known statuses to css classes', () => {
    expect(statusClass('OK')).toBe('ok')
    expect(statusClass('WARN')).toBe('warn')
    expect(statusClass('ALARM')).toBe('alarm')
  })
  it('defaults unknown for null/garbage', () => {
    expect(statusClass(null)).toBe('unknown')
    expect(statusClass('weird')).toBe('unknown')
  })
})

describe('statusLabel', () => {
  it('echoes known status, Unknown otherwise', () => {
    expect(statusLabel('ALARM')).toBe('ALARM')
    expect(statusLabel(undefined)).toBe('Unknown')
  })
})

describe('harmonicLabel', () => {
  it('maps index to a harmonic of 50 Hz', () => {
    expect(harmonicLabel(0)).toBe('50 Hz')
    expect(harmonicLabel(1)).toBe('100 Hz')
    expect(harmonicLabel(15)).toBe('800 Hz')
  })
})

describe('fmtScore', () => {
  it('formats sigma to one decimal', () => {
    expect(fmtScore(1.84)).toBe('1.8σ')
    expect(fmtScore(10)).toBe('10.0σ')
  })
})

describe('fmtTime', () => {
  it('renders hh:mm:ss', () => {
    expect(fmtTime(1717000000)).toMatch(/\d{2}:\d{2}:\d{2}/)
  })
})
