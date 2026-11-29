import type { ReactNode } from 'react'

export function PageHeader({ title, subtitle }: { title: string; subtitle: string }) {
  return (
    <div className="page-header">
      <h1>{title}</h1>
      <p>{subtitle}</p>
    </div>
  )
}

export function Card({ children, className = '' }: { children: ReactNode; className?: string }) {
  return <section className={`card ${className}`}>{children}</section>
}

export function Kpi({ icon, title, value, detail, tone = 'green' }: {
  icon: string
  title: string
  value: string
  detail: string
  tone?: 'green' | 'red' | 'blue' | 'amber'
}) {
  return (
    <Card className={`kpi kpi-${tone}`}>
      <div className="kpi-icon">{icon}</div>
      <div>
        <div className="kpi-title">{title}</div>
        <div className="kpi-value">{value}</div>
        <div className="kpi-detail">{detail}</div>
      </div>
    </Card>
  )
}

export function StatusBadge({ children, tone }: { children: ReactNode; tone: 'green' | 'yellow' | 'red' | 'gray' }) {
  return <span className={`status status-${tone}`}>{children}</span>
}

export function EmptyState({ text }: { text: string }) {
  return <div className="empty-state">{text}</div>
}

export function ErrorBox({ message }: { message?: string }) {
  if (!message) return null
  return <div className="error-box">{message}</div>
}
