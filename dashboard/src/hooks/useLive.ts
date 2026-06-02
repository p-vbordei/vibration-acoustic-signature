import { useEffect, useState } from 'react'
import { api, openLive } from '../api'
import type { Spectrum, TopFeature } from '../types'

export interface TrendPoint {
  t: number
  h: number[]
  score: number
}

export interface LiveState {
  status: string | null
  score: number
  top: TopFeature[]
  spectrum: Spectrum | null
  trend: TrendPoint[]
}

const EMPTY: LiveState = { status: null, score: 0, top: [], spectrum: null, trend: [] }
const MAX_TREND = 120

export function useLive(deviceId: string | null): LiveState {
  const [state, setState] = useState<LiveState>(EMPTY)

  useEffect(() => {
    if (!deviceId) {
      setState(EMPTY)
      return
    }
    let active = true

    Promise.all([
      api.telemetry(deviceId, MAX_TREND).catch(() => []),
      api.latestSpectrum(deviceId).catch(() => null),
    ]).then(([rows, spec]) => {
      if (!active) return
      const trend = [...rows].reverse().map((r) => ({ t: r.received_at, h: r.h, score: r.score }))
      const last = rows[0]
      setState({
        spectrum: spec,
        trend,
        status: last?.status ?? null,
        score: last?.score ?? 0,
        top: last?.top ?? [],
      })
    })

    const dispose = openLive(deviceId, (m) => {
      if (!active) return
      setState((s) => {
        if (m.kind === 'telemetry') {
          const point: TrendPoint = { t: m.received_at, h: m.features.h, score: m.score }
          return {
            ...s,
            status: m.status,
            score: m.score,
            top: m.top,
            trend: [...s.trend, point].slice(-MAX_TREND),
          }
        }
        if (m.kind === 'alert') {
          return { ...s, status: m.status, score: m.score }
        }
        if (m.kind === 'spectrum') {
          return {
            ...s,
            spectrum: { device_id: deviceId, received_at: m.received_at, bin_hz: m.bin_hz, mag: m.mag },
          }
        }
        return s
      })
    })

    return () => {
      active = false
      dispose()
    }
  }, [deviceId])

  return state
}
