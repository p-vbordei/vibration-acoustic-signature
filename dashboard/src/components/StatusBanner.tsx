import { statusClass, statusLabel, fmtScore } from '../lib/status'
import type { TopFeature } from '../types'

export function StatusBanner({
  status,
  score,
  top,
}: {
  status: string | null
  score: number
  top: TopFeature[]
}) {
  const cls = statusClass(status)
  return (
    <div className={`banner ${cls}`}>
      <div>
        <div className={`status ${cls}`}>{statusLabel(status)}</div>
        <div className="score">max deviation {fmtScore(score)}</div>
        {top.length > 0 && (
          <div className="top">
            {top.map((t) => `${t.name} ${t.z.toFixed(1)}σ`).join('   ')}
          </div>
        )}
      </div>
    </div>
  )
}
