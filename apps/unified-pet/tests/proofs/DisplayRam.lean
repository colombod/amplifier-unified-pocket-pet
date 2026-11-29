import Std

namespace DisplayRam

-- The pinned S3 LVGL 9 port allocates one native RGB565 draw strip and a
-- second equally sized strip for software rotation. Only scratch is moved.
def stripBytes : Nat := 368 * 30 * 2
def accepts (internal largest external : Nat) : Prop :=
  200 * 1024 ≤ internal ∧ 32 * 1024 ≤ largest ∧ 3 * 1024 * 1024 ≤ external

-- If the allocation that formerly occupied internal RAM moves, spending up
-- to 2,851 of the reclaimed bytes elsewhere still meets the same floor.
-- The largest contiguous block is measured separately, never inferred.
theorem projected_admission (spent internal largest external : Nat)
    (move : internal + spent = 185571 + stripBytes)
    (drift : spent ≤ 2851) (contiguous : 32768 ≤ largest)
    (capacity : 8279596 - stripBytes ≤ external) :
    accepts internal largest external := by
  unfold accepts
  unfold stripBytes at *
  omega

theorem no_credit_on_fallback (largest external : Nat) :
    ¬ accepts 185571 largest external := by
  unfold accepts
  omega

theorem one_more_byte_exhausts_margin (largest external : Nat) :
    ¬ accepts (185571 + stripBytes - 2852) largest external := by
  unfold accepts stripBytes
  omega

end DisplayRam

-- The host runner feeds these same threshold neighbours to the production C guard.
instance (i l e : Nat) : Decidable (DisplayRam.accepts i l e) :=
  inferInstanceAs (Decidable (200 * 1024 ≤ i ∧ 32 * 1024 ≤ l ∧ 3 * 1024 * 1024 ≤ e))

def main : IO Unit := do
  for internal in [185571, 204799, 204800, 207651] do
    for largest in [32767, 32768, 81920] do
      for external in [3145727, 3145728, 8257516] do
        let ok := decide (DisplayRam.accepts internal largest external)
        IO.println s!"{internal} {largest} {external} {if ok then 1 else 0}"
