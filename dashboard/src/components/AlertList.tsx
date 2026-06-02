import { statusClass, fmtTime } from '../lib/status'
import type { AlertRow } from '../types'

export function AlertList({ alerts }: { alerts: AlertRow[] }) {
  if (alerts.length === 0) return <div className="sub">No alerts</div>
  return (
    <ul className="alerts">
      {alerts.map((a) => (
        <li key={a.id}>
          <span className={`lvl ${statusClass(a.status)}`}>
            {a.status} · {a.score.toFixed(1)}σ
          </span>
          <time>{fmtTime(a.received_at)}</time>
        </li>
      ))}
    </ul>
  )
}
