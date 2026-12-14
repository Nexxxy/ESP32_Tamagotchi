---
type: plan
status: aktiv
hub: true
---

# Plan: Was kommt

`plan/` enthält nur:

- den **offenen Entwurf** `draft_<slug>.md`, falls gerade ein Feature im
  Planungsmodus läuft (höchstens einer),
- [[todo]] — Backlog: Bugs, Ideen, durchgeplante Vorhaben,
- [[open-questions]] — Fragen ohne offenen Entwurf.

Wie ein Feature läuft: `/feature-start <Idee>` legt auf Nachfrage Branch und
Entwurf an, `/feature-finish` arbeitet das Ergebnis in die Doku ein und löscht
den Entwurf. Die Regeln stehen in [[doc-guide#Entwürfe und Planungsmodus]].
Entscheidungen landen im [[decisions|Entscheidungs-Log]], der verbindliche
Produkt-Scope steht in [[spec]].

## Bestand

![[plan.base]]
