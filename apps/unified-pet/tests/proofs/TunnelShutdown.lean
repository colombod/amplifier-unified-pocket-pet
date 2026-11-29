import Std

namespace TunnelShutdown

-- One shutdown attempt (possibly retried) of a fixed cohort of started workers.
-- A worker in its last RTOS call may still touch shared state. A released worker
-- may still run kernel-only cleanup. Only the first n slots own the resource.
inductive Phase where | working | finishing | released deriving DecidableEq
inductive Protocol where | eventBit | finalStore
inductive Action where | beginExit (i : Nat) | touch (i : Nat) | release (i : Nat)
  | observe | timeout | reclaim

structure State where
  phase : Nat → Phase
  cursor : Nat := 0
  reclaimed : Bool := false

def initial : State := { phase := fun _ => .working }

def setPhase (s : State) (i : Nat) (p : Phase) : State :=
  { s with phase := fun j => if j = i then p else s.phase j }

def visible : Protocol → Phase → Prop
  | .eventBit, p => p ≠ .working
  | .finalStore, p => p = .released

-- Scheduler chooses a worker or the owner at each step. In particular, the
-- worker's touch has NO guard on reclaimed: exclusion must follow from the proof.
inductive Step (p : Protocol) (n : Nat) (s : State) : Action → State → Prop where
  | beginExit (i : Nat) : i < n → s.phase i = .working →
      Step p n s (.beginExit i) (setPhase s i .finishing)
  | touch (i : Nat) : i < n → s.phase i ≠ .released → Step p n s (.touch i) s
  | release (i : Nat) : i < n → s.phase i = .finishing →
      Step p n s (.release i) (setPhase s i .released)
  | observe : s.reclaimed = false → s.cursor < n → visible p (s.phase s.cursor) →
      Step p n s .observe { s with cursor := s.cursor + 1 }
  | timeout : s.reclaimed = false →
      Step p n s .timeout { s with cursor := 0 }
  | reclaim : s.reclaimed = false → s.cursor = n →
      Step p n s .reclaim { s with reclaimed := true }

inductive Reachable (p : Protocol) (n : Nat) : State → Prop where
  | start : Reachable p n initial
  | next : Reachable p n s → Step p n s a t → Reachable p n t

-- One worker, one owner. The event is visible before the setter's final read.
theorem early_signal_counterexample :
    ∃ s, Reachable .eventBit 1 s ∧ s.reclaimed = true ∧ Step .eventBit 1 s (.touch 0) s := by
  let exiting := setPhase initial 0 .finishing
  have h₁ : Reachable .eventBit 1 exiting :=
    .next .start (.beginExit 0 (by decide) rfl)
  have h₂ : Reachable .eventBit 1 { exiting with cursor := 1 } :=
    .next h₁ (.observe rfl (by decide) (by simp [visible, exiting, setPhase, initial]))
  have h₃ := Reachable.next h₂ (.reclaim rfl rfl)
  exact ⟨_, h₃, rfl, .touch 0 (by decide) (by decide)⟩

-- While scanning, every slot already passed has released. A later slot may
-- release early; it must stay released until this cohort has been reclaimed.
private def Inv (n : Nat) (s : State) : Prop :=
  (∀ i, i < s.cursor → s.phase i = .released) ∧ (s.reclaimed = true → s.cursor = n)

private theorem preserved (inv : Inv n s) (step : Step .finalStore n s a t) : Inv n t := by
  obtain ⟨scanned, full⟩ := inv
  cases step with
  | beginExit i _ working =>
    refine ⟨?_, full⟩
    intro j earlier
    have diff : j ≠ i := by
      intro same
      subst j
      rw [scanned i earlier] at working
      contradiction
    simpa [setPhase, diff] using scanned j earlier
  | touch => exact ⟨scanned, full⟩
  | release i _ _ =>
    refine ⟨?_, full⟩
    intro j earlier
    by_cases same : j = i
    · simp [setPhase, same]
    · simpa [setPhase, same] using scanned j earlier
  | observe live _ observed =>
    refine ⟨?_, by simp [live]⟩
    intro j earlier
    change j < s.cursor + 1 at earlier
    by_cases same : j = s.cursor
    · subst j; exact observed
    · exact scanned j (by omega)
  | timeout live => exact ⟨by simp, by simp [live]⟩
  | reclaim _ complete => exact ⟨scanned, fun _ => complete⟩

private theorem reachable_inv (reach : Reachable .finalStore n s) : Inv n s := by
  induction reach with
  | start => simp [Inv, initial]
  | next _ step ih => exact preserved ih step

theorem released_before_reclaim (reach : Reachable .finalStore n s)
    (gone : s.reclaimed = true) (started : i < n) : s.phase i = .released := by
  have inv := reachable_inv reach
  exact inv.1 i (by simpa [inv.2 gone] using started)

theorem no_access_after_reclaim (reach : Reachable .finalStore n s)
    (gone : s.reclaimed = true) : ¬ Step .finalStore n s (.touch i) t := by
  intro next
  cases next with
  | touch _ started active => exact active (released_before_reclaim reach gone started)

theorem timeout_retains (step : Step p n s .timeout t) :
    t.reclaimed = false ∧ t.phase = s.phase ∧ t.cursor = 0 := by
  cases step with
  | timeout live => exact ⟨live, rfl, rfl⟩

-- Construct a finite path FROM the current state, using only owner actions.
inductive OwnerDrains (n : Nat) : State → Prop where
  | finish : Step .finalStore n s .reclaim t → OwnerDrains n s
  | advance : Step .finalStore n s .observe t → OwnerDrains n t → OwnerDrains n s

theorem reclaim_possible_when_released (remaining : Nat) :
    ∀ {s : State}, s.reclaimed = false → s.cursor + remaining = n →
    (∀ i, i < n → s.phase i = .released) → OwnerDrains n s := by
  induction remaining with
  | zero =>
    intro s live allSeen _
    exact .finish (.reclaim live (by omega))
  | succ k ih =>
    intro s live rest allReleased
    have inside : s.cursor < n := by omega
    apply OwnerDrains.advance (.observe live inside (allReleased _ inside))
    apply ih (s := {s with cursor := s.cursor + 1}) live
    · change s.cursor + 1 + k = n
      omega
    · exact allReleased

-- Executable fixed-snapshot oracle for an immediate check of the C wait loop.
def mayReclaim (started mask : Nat) : Bool :=
  (List.range started).all (fun i => mask.testBit i)

theorem oracle_iff (started mask : Nat) :
    mayReclaim started mask = true ↔ ∀ i, i < started → mask.testBit i = true := by
  simp [mayReclaim]

end TunnelShutdown

def main : IO Unit := do
  for started in List.range 5 do
    for mask in List.range 16 do
      let ok := TunnelShutdown.mayReclaim started mask
      IO.println s!"{started} {mask} {if ok then 1 else 0}"
