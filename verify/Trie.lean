import Std

/-! SKey finite dictionaries over already folded symbols: trie membership,
prefix viability and dead paths. Table results assume `Represents`; policy
results depend on the stated language and projection hypotheses. This does
not verify folding, the Python generator, concrete C tables or Vietnamese
orthography. -/
namespace SKey.Trie

abbrev Symbol := UInt8
abbrev Word := List Symbol
abbrev Dictionary := List Word

inductive Tree
  | dead
  | node (accept : Bool) (children : Symbol → Tree)

def terminal : Tree → Bool
  | .dead => false
  | .node hit _ => hit

def step : Tree → Symbol → Tree
  | .dead, _ => .dead
  | .node _ next, c => next c

def walk (t : Tree) : Word → Tree
  | [] => t
  | c :: cs => walk (step t c) cs

def insert : Word → Tree → Tree
  | [], t => .node true (step t)
  | c :: cs, t => .node (terminal t) fun a =>
      if a = c then insert cs (step t c) else step t a

def build : Dictionary → Tree
  | [] => .dead
  | w :: ws => insert w (build ws)

@[simp] theorem walk_dead (xs : Word) : walk .dead xs = .dead := by
  induction xs <;> simp_all [walk, step]

@[simp] theorem inserted (w : Word) (t : Tree) : insert w t ≠ .dead := by
  cases w <;> simp [insert]

theorem insert_accepts (w xs : Word) (t : Tree) :
    terminal (walk (insert w t) xs) = true ↔
      xs = w ∨ terminal (walk t xs) = true := by
  induction w generalizing xs t with
  | nil => cases xs <;> simp [walk, insert, step, terminal]
  | cons c cs ih =>
    cases xs with
    | nil => simp [walk, insert, terminal]
    | cons x ys =>
      by_cases h : x = c
      · subst x; simp [walk, insert, step, ih]
      · simp [walk, insert, step, h]

theorem insert_live (w xs : Word) (t : Tree) :
    walk (insert w t) xs ≠ .dead ↔
      (∃ ys, xs ++ ys = w) ∨ walk t xs ≠ .dead := by
  induction w generalizing xs t with
  | nil => cases xs <;> simp [walk, insert, step]
  | cons c cs ih =>
    cases xs with
    | nil => simp [walk]
    | cons x ys =>
      by_cases h : x = c
      · subst x; simp [walk, insert, step, ih]
      · simp [walk, insert, step, h]

theorem accepts_iff (ws : Dictionary) (xs : Word) :
    terminal (walk (build ws) xs) = true ↔ xs ∈ ws := by
  induction ws with
  | nil => simp [build, terminal]
  | cons w ws ih => simp only [build, insert_accepts, ih, List.mem_cons]

theorem live_iff (ws : Dictionary) (xs : Word) :
    walk (build ws) xs ≠ .dead ↔ ∃ ys, xs ++ ys ∈ ws := by
  induction ws with
  | nil => simp [build]
  | cons w ws ih => simp only [build, insert_live, ih, List.mem_cons, exists_or]

/-- A table implementation may use a sparse edge array and binary search.
    The representation law only concerns individual states and transitions. -/
structure Table where
  advance : Nat → Symbol → Nat
  accept : Nat → Bool

structure Represents (a : Table) (ws : Dictionary) (decode : Nat → Tree) : Prop where
  root : decode 1 = build ws
  missing : ∀ q, decode q = .dead ↔ q = 0
  terminal_bit : ∀ q, a.accept q = terminal (decode q)
  edge : ∀ q c, decode (a.advance q c) = step (decode q) c

def run (a : Table) (q : Nat) : Word → Nat
  | [] => q
  | c :: cs => run a (a.advance q c) cs

variable {a : Table} {ws : Dictionary} {decode : Nat → Tree}

theorem refinement (h : Represents a ws decode) (q : Nat) (xs : Word) :
    decode (run a q xs) = walk (decode q) xs := by
  induction xs generalizing q with
  | nil => rfl
  | cons x xs ih => simp only [run, walk, ih, h.edge]

theorem recognizes (h : Represents a ws decode) (xs : Word) :
    a.accept (run a 1 xs) = true ↔ xs ∈ ws := by
  rw [h.terminal_bit, refinement h, h.root, accepts_iff]

theorem viable (h : Represents a ws decode) (xs : Word) :
    run a 1 xs ≠ 0 ↔ ∃ ys, xs ++ ys ∈ ws := by
  have same : decode (run a 1 xs) ≠ .dead ↔ run a 1 xs ≠ 0 := not_congr (h.missing _)
  rw [← same, refinement h, h.root, live_iff]

theorem impossible (h : Represents a ws decode) (xs : Word) :
    run a 1 xs = 0 ↔ ∀ ys, xs ++ ys ∉ ws := by
  simpa using not_congr (viable h xs)

/-- Deadness persists under append. An edit to an earlier symbol requires replay. -/
theorem dead_persists (h : Represents a ws decode) (xs ys : Word)
    (dead : run a 1 xs = 0) : run a 1 (xs ++ ys) = 0 := by
  apply (impossible h _).mpr
  intro zs
  rw [List.append_assoc]
  exact (impossible h xs).mp dead (ys ++ zs)

abbrev Text := List UInt32

/-- Ordinary composition only. Literal and cancellation paths bypass these guards.
    A replay after a modifier always uses the current candidate from the root. -/
def render (relaxed : Table) (fold : UInt32 → Symbol) (raw shown : Text) : Text :=
  if run relaxed 1 (shown.map fold) = 0 then raw else shown

def finish (exactTable : Table) (shape : UInt32 → Symbol) (toneOK : Bool)
    (raw shown : Text) : Text :=
  if exactTable.accept (run exactTable 1 (shown.map shape)) && toneOK then shown else raw

theorem render_restores (h : Represents a ws decode)
    (fold : UInt32 → Symbol) (raw shown : Text)
    (blocked : ∀ ys, shown.map fold ++ ys ∉ ws) :
    render a fold raw shown = raw := by
  simp only [render, if_pos ((impossible h _).mpr blocked)]

/-- If the relaxed lexicon contains every projected exact entry, a prefix
    that can still become an exact entry survives the early rejection check. -/
theorem render_preserves_prefix (h : Represents a ws decode)
    (exactWords : Dictionary) (shape : UInt32 → Symbol) (project : Symbol → Symbol)
    (covers : ∀ w ∈ exactWords, w.map project ∈ ws)
    (raw shown : Text) (completes : ∃ ys, shown.map shape ++ ys ∈ exactWords) :
    render a (project ∘ shape) raw shown = shown := by
  obtain ⟨ys, hit⟩ := completes
  have live : run a 1 (shown.map (project ∘ shape)) ≠ 0 := by
    apply (viable h _).mpr
    exact ⟨ys.map project, by simpa [List.map_append, List.map_map] using covers _ hit⟩
  exact if_neg live

theorem finish_restores (h : Represents a ws decode)
    (shape : UInt32 → Symbol) (toneOK : Bool) (raw shown : Text)
    (blocked : shown.map shape ∉ ws ∨ toneOK = false) :
    finish a shape toneOK raw shown = raw := by
  unfold finish
  apply if_neg
  rw [Bool.and_eq_true, recognizes h]
  rcases blocked with bad | bad
  · exact fun ok => bad ok.1
  · simp [bad]

theorem finish_preserves (h : Represents a ws decode)
    (shape : UInt32 → Symbol) (raw shown : Text) (hit : shown.map shape ∈ ws) :
    finish a shape true raw shown = shown := by
  simp [finish, (recognizes h _).mpr hit]

#print axioms recognizes
#print axioms viable
#print axioms dead_persists
#print axioms render_restores
#print axioms render_preserves_prefix
#print axioms finish_restores
#print axioms finish_preserves
end SKey.Trie
