export type Status = 'OK' | 'WARN' | 'ALARM'

export interface Device {
  device_id: string
  fw: string | null
  last_status: string | null
  last_seen: number | null
  baseline_approved_at: number | null
}

export interface TopFeature {
  name: string
  z: number
}

export interface TelemetryRow {
  id: number
  device_id: string
  device_ts: number
  received_at: number
  status: Status
  score: number
  rms: number
  nonharm: number
  h: number[]
  top: TopFeature[]
}

export interface Spectrum {
  device_id: string
  received_at: number
  bin_hz: number
  mag: number[]
}

export interface AlertRow {
  id: number
  device_id: string
  received_at: number
  status: Status
  score: number
  top: TopFeature[]
}

export type LiveMsg =
  | { kind: 'connected'; device_id: string }
  | {
      kind: 'telemetry'
      received_at: number
      status: Status
      score: number
      features: { rms: number; nonharm: number; h: number[] }
      top: TopFeature[]
    }
  | { kind: 'alert'; received_at: number; status: Status; score: number }
  | { kind: 'spectrum'; received_at: number; bin_hz: number; mag: number[] }
