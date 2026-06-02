import { useEffect, useState } from 'react'
import { api } from './api'
import { useLive } from './hooks/useLive'
import { FleetList } from './components/FleetList'
import { StatusBanner } from './components/StatusBanner'
import { SpectrumChart } from './components/SpectrumChart'
import { TrendChart } from './components/TrendChart'
import { AlertList } from './components/AlertList'
import type { Device, AlertRow } from './types'

export function App() {
  const [devices, setDevices] = useState<Device[]>([])
  const [selected, setSelected] = useState<string | null>(null)
  const [alerts, setAlerts] = useState<AlertRow[]>([])
  const live = useLive(selected)

  useEffect(() => {
    let active = true
    const load = () =>
      api.devices().then((d) => active && setDevices(d)).catch(() => {})
    load()
    const t = setInterval(load, 5000)
    return () => {
      active = false
      clearInterval(t)
    }
  }, [])

  useEffect(() => {
    if (!selected && devices.length > 0) setSelected(devices[0].device_id)
  }, [devices, selected])

  useEffect(() => {
    if (!selected) {
      setAlerts([])
      return
    }
    let active = true
    const load = () =>
      api.alerts(selected, 50).then((a) => active && setAlerts(a)).catch(() => {})
    load()
    const t = setInterval(load, 5000)
    return () => {
      active = false
      clearInterval(t)
    }
  }, [selected])

  const approve = () => {
    if (selected) api.approveBaseline(selected).catch(() => {})
  }

  return (
    <div className="app">
      <aside className="sidebar">
        <h1>Vibration Signature</h1>
        <div className="sub">Transformer fleet</div>
        <FleetList devices={devices} selected={selected} onSelect={setSelected} />
      </aside>
      <main className="main">
        {!selected ? (
          <div className="empty">Select a device</div>
        ) : (
          <>
            <StatusBanner status={live.status} score={live.score} top={live.top} />
            <div className="grid">
              <div className="card">
                <h2>
                  Live spectrum
                  {live.spectrum ? ` · ${live.spectrum.mag.length} bins` : ''}
                </h2>
                {live.spectrum ? (
                  <SpectrumChart binHz={live.spectrum.bin_hz} mag={live.spectrum.mag} />
                ) : (
                  <div className="sub">Waiting for spectrum…</div>
                )}
              </div>
              <div className="card">
                <h2>Harmonic trends (100 / 200 / 300 Hz)</h2>
                {live.trend.length > 0 ? (
                  <TrendChart trend={live.trend} />
                ) : (
                  <div className="sub">Waiting for telemetry…</div>
                )}
              </div>
              <div className="card">
                <div
                  style={{ display: 'flex', justifyContent: 'space-between', alignItems: 'center' }}
                >
                  <h2 style={{ margin: 0 }}>Alerts</h2>
                  <button className="approve" onClick={approve}>
                    Approve baseline
                  </button>
                </div>
                <div style={{ marginTop: 12 }}>
                  <AlertList alerts={alerts} />
                </div>
              </div>
            </div>
          </>
        )}
      </main>
    </div>
  )
}
