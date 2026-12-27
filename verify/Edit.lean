import Std

/-! SKey suffix edits on lists of UInt32. A longest common prefix gives
reconstruction and minimal erase/insert counts. Synchronization assumes an
initially synchronized display and faithful application of every edit.
No refinement of the C implementation, Unicode or host APIs is proved. -/

namespace SKey

abbrev Text := List UInt32

def keep : Text → Text → Nat
  | a :: xs, b :: ys => if a = b then keep xs ys + 1 else 0
  | _, _ => 0

structure Edit where
  erase : Nat
  insert : Text

def diff (xs ys : Text) : Edit :=
  ⟨xs.length - keep xs ys, ys.drop (keep xs ys)⟩

def applyEdit (xs : Text) (e : Edit) : Text :=
  xs.take (xs.length - e.erase) ++ e.insert

theorem retained (xs ys : Text) :
    keep xs ys ≤ xs.length ∧ keep xs ys ≤ ys.length ∧
    xs.take (keep xs ys) = ys.take (keep xs ys) := by
  induction xs generalizing ys with
  | nil => simp [keep]
  | cons a xs ih =>
    cases ys with
    | nil => simp [keep]
    | cons b ys =>
      by_cases h : a = b
      · subst b
        simpa [keep] using ih ys
      · simp [keep, h]

theorem maximal (xs ys : Text) (k : Nat)
    (hx : k ≤ xs.length) (hy : k ≤ ys.length)
    (same : xs.take k = ys.take k) : k ≤ keep xs ys := by
  induction xs generalizing ys k with
  | nil => simp at hx; simp [hx]
  | cons a xs ih =>
    cases ys with
    | nil => simp at hy; simp [hy]
    | cons b ys =>
      cases k with
      | zero => simp
      | succ p =>
        simp at same
        obtain ⟨rfl, ht⟩ := same
        have recStep := ih ys p (by simpa using hx) (by simpa using hy) ht
        simpa [keep] using recStep

theorem reconstruct (xs ys : Text) : applyEdit xs (diff xs ys) = ys := by
  obtain ⟨hx, _, eq⟩ := retained xs ys
  have cut : xs.length - (xs.length - keep xs ys) = keep xs ys := by omega
  simp only [applyEdit, diff, cut, eq, List.take_append_drop]

/-- Any other valid suffix edit reaching ys erases and inserts at least as much. -/
theorem shortest (xs ys : Text) (other : Edit)
    (safe : other.erase ≤ xs.length) (h : applyEdit xs other = ys) :
    (diff xs ys).erase ≤ other.erase ∧
    (diff xs ys).insert.length ≤ other.insert.length := by
  have le : xs.length - other.erase ≤ xs.length := Nat.sub_le _ _
  have len : ys.length = xs.length - other.erase + other.insert.length := by
    rw [← h]
    simp [applyEdit, List.length_take, Nat.min_eq_left le]
  have same : xs.take (xs.length - other.erase) = ys.take (xs.length - other.erase) := by
    rw [← h]
    simp [applyEdit, List.take_append, List.length_take, Nat.min_eq_left le]
  have best := maximal xs ys _ le (by omega) same
  simp only [diff, List.length_drop]
  omega

/-- Plans use the engine's previous target. Execution uses the host's actual text. -/
def displayTrace (engine host : Text) : List Text → List Text
  | [] => []
  | target :: later =>
    let shown := applyEdit host (diff engine target)
    shown :: displayTrace target shown later

/-- If the host starts synchronized and applies each edit exactly, every prefix
    displays its target, for any finite sequence of targets. -/
theorem synchronized (xs : Text) (targets : List Text) :
    displayTrace xs xs targets = targets := by
  induction targets generalizing xs with
  | nil => rfl
  | cons first later ih =>
    simp only [displayTrace, reconstruct, ih]

#print axioms reconstruct
#print axioms shortest
#print axioms synchronized

end SKey
