import { statusClass } from '../lib/status'
import type { Device } from '../types'

export function FleetList({
  devices,
  selected,
  onSelect,
}: {
  devices: Device[]
  selected: string | null
  onSelect: (id: string) => void
}) {
  if (devices.length === 0) return <div className="sub">No devices yet</div>
  return (
    <div>
      {devices.map((d) => (
        <div
          key={d.device_id}
          className={`device ${d.device_id === selected ? 'active' : ''}`}
          onClick={() => onSelect(d.device_id)}
        >
          <span className={`chip ${statusClass(d.last_status)}`} />
          <div>
            <div className="name">{d.device_id}</div>
            <div className="meta">{d.fw ? `fw ${d.fw}` : '—'}</div>
          </div>
        </div>
      ))}
    </div>
  )
}
