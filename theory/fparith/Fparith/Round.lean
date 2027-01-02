import Fparith.Wide
import Fparith.Spec

/-!
# fparith, the magnitude up, and down with its rounding

- `raised`, `raised_value`. `wide_raised` gives the magnitude times a power of 2.
- `shifted`, `shifted_state`. The loop of `wide_rounded`. It halves the magnitude, and its two bits tell whether what went
  is none, below a half, a half, or above it.
- `signed`. The number of a magnitude and a sign.
- `rounded`, `rounded_by`. `wide_rounded` gives the number that the round of the call asks for, on both sides of 0.
-/

namespace Fparith

/-- `wide_raised`. -/
def raised (w : Wide) : Nat → Wide
  | 0 => w
  | k + 1 => grown (raised w k) 0

/-- A magnitude below `2 ^ 191` has room for one bit more in its high word. -/
theorem room_of (w : Wide) (hw : w.Words)
    (h : w.value < 3138550867693340381917894711603833208051177722232017256448) : w.c < 9223372036854775808 := by
  obtain ⟨ha, hb, hc⟩ := hw
  simp only [Wide.value] at h
  omega

/-- The magnitude `k` bits up is the magnitude times `2 ^ k`. -/
theorem raised_value (w : Wide) (hw : w.Words) : ∀ k : Nat,
    2 ^ k * w.value ≤ 3138550867693340381917894711603833208051177722232017256448 →
    (raised w k).value = 2 ^ k * w.value ∧ (raised w k).Words
  | 0, _ => by simp [raised, hw]
  | k + 1, h => by
    have double : 2 ^ (k + 1) * w.value = 2 * (2 ^ k * w.value) := by
      rw [Nat.pow_succ, Nat.mul_comm (2 ^ k) 2, Nat.mul_assoc]
    rw [double] at h
    obtain ⟨value, words⟩ := raised_value w hw k (by omega)
    have step := grown_value (raised w k) 0 words (by omega) (room_of _ words (by omega))
    refine ⟨?_, step.2⟩
    simp only [raised]
    rw [step.1, value, double, Nat.add_zero]

/-- The state of the loop of `wide_rounded`: the magnitude, the last bit that went, and whether one before it did. -/
structure Shifted where
  wide : Wide
  half : Nat
  sticky : Nat

/-- The loop of `wide_rounded` after `k` bits. -/
def shifted (w : Wide) : Nat → Shifted
  | 0 => ⟨w, 0, 0⟩
  | k + 1 =>
    let s := shifted w k
    ⟨halved s.wide, s.wide.a % 2, if s.sticky = 1 ∨ s.half = 1 then 1 else 0⟩

/-- One bit more of the loop. `r` is the rest below `p`, `h` and `s` are its two bits, and `b` is the bit that goes. -/
theorem bits_step (p r b h s : Nat) (rest : r < p) (hb : b = 0 ∨ b = 1) (half : h ≤ 1) (sticky : s ≤ 1)
    (none : r = 0 ↔ h = 0 ∧ s = 0) :
    (2 * (r + p * b) > 2 * p ↔ b = 1 ∧ (if s = 1 ∨ h = 1 then 1 else 0) = 1) ∧
      (2 * (r + p * b) = 2 * p ↔ b = 1 ∧ (if s = 1 ∨ h = 1 then 1 else 0) = 0) ∧
      (r + p * b = 0 ↔ b = 0 ∧ (if s = 1 ∨ h = 1 then 1 else 0) = 0) := by
  have both : (s = 1 ∨ h = 1) ↔ r ≠ 0 := by
    constructor
    · intro went zero
      have := none.mp zero
      omega
    · intro some
      by_cases s0 : s = 1
      · exact Or.inl s0
      · by_cases h0 : h = 1
        · exact Or.inr h0
        · exact absurd (none.mpr ⟨by omega, by omega⟩) some
  by_cases zero : r = 0
  · have went : ¬(s = 1 ∨ h = 1) := fun w => (both.mp w) zero
    rw [ite_eq_right went, zero]
    rcases hb with e | e <;> rw [e]
    · refine ⟨⟨?_, ?_⟩, ⟨?_, ?_⟩, ⟨?_, ?_⟩⟩ <;> intro x <;> omega
    · refine ⟨⟨?_, ?_⟩, ⟨?_, ?_⟩, ⟨?_, ?_⟩⟩ <;> intro x <;> omega
  · have went : s = 1 ∨ h = 1 := both.mpr zero
    rw [ite_eq_left went]
    rcases hb with e | e <;> rw [e]
    · refine ⟨⟨?_, ?_⟩, ⟨?_, ?_⟩, ⟨?_, ?_⟩⟩ <;> intro x <;> omega
    · refine ⟨⟨?_, ?_⟩, ⟨?_, ?_⟩, ⟨?_, ?_⟩⟩ <;> intro x <;> omega

/-- After `k` bits the magnitude is the quotient by `2 ^ k`, and the two bits give the order of the rest and a half. -/
theorem shifted_state (w : Wide) (hw : w.Words) : ∀ k : Nat,
    (shifted w k).wide.value = w.value / 2 ^ k ∧ (shifted w k).wide.Words ∧
      (shifted w k).half ≤ 1 ∧ (shifted w k).sticky ≤ 1 ∧
      (2 * (w.value % 2 ^ k) > 2 ^ k ↔ (shifted w k).half = 1 ∧ (shifted w k).sticky = 1) ∧
      (2 * (w.value % 2 ^ k) = 2 ^ k ↔ (shifted w k).half = 1 ∧ (shifted w k).sticky = 0) ∧
      (w.value % 2 ^ k = 0 ↔ (shifted w k).half = 0 ∧ (shifted w k).sticky = 0)
  | 0 => by simp [shifted, hw, Nat.mod_one]
  | k + 1 => by
    obtain ⟨value, words, half, sticky, _, _, none⟩ := shifted_state w hw k
    have step := halved_value (shifted w k).wide words
    have bit := low_bit (shifted w k).wide
    have pos : 0 < 2 ^ k := Nat.two_pow_pos k
    have rest := Nat.mod_lt w.value pos
    have parts : w.value % 2 ^ (k + 1) = w.value % 2 ^ k + 2 ^ k * (w.value / 2 ^ k % 2) := Nat.mod_pow_succ
    have quotient : w.value / 2 ^ (k + 1) = w.value / 2 ^ k / 2 := by rw [Nat.pow_succ, Nat.div_div_eq_div_mul]
    have power : 2 ^ (k + 1) = 2 * 2 ^ k := by rw [Nat.pow_succ, Nat.mul_comm]
    rw [value] at step bit
    simp only [shifted]
    rw [parts, quotient, power, bit]
    exact ⟨step.1, step.2, by omega, by split <;> omega,
      bits_step _ _ _ _ _ rest (by omega) half sticky none⟩

/-- The number of a magnitude, with its sign. -/
def signed (isBelow : Bool) (m : Nat) : Int := if isBelow then -(m : Int) else m

/-- `wide_rounded`: the nearest of the magnitude, or the next one where a number below 0 lost a bit,
or the magnitude as it is. -/
def rounded (w : Wide) (down : Nat) (isBelow : Bool) (style : Style) : Wide :=
  let s := shifted w down
  let nearest := if s.half = 1 ∧ (s.sticky = 1 ∨ s.wide.a % 2 = 1) then 1 else 0
  let cut := if isBelow = true ∧ (s.half = 1 ∨ s.sticky = 1) then 1 else 0
  next s.wide (match style with
    | .nearest => nearest
    | .down => cut
    | .zero => 0
    | .up => if isBelow = false ∧ (s.half = 1 ∨ s.sticky = 1) then 1 else 0
    | .halfUp => if s.half = 1 ∧ (s.sticky = 1 ∨ isBelow = false) then 1 else 0)

/-- The quotient and the rest of a number below 0, from those of its magnitude. -/
theorem negative_parts (v p : Nat) (pos : 0 < p) :
    (-(v : Int)) / (p : Int) = (if v % p = 0 then -((v / p : Nat) : Int) else -((v / p : Nat) : Int) - 1) ∧
      (-(v : Int)) % (p : Int) = (if v % p = 0 then 0 else (p : Int) - (v % p : Nat)) := by
  have parts : (p : Int) * (v / p : Nat) + (v % p : Nat) = v := by exact_mod_cast Nat.div_add_mod v p
  have rest : ((v % p : Nat) : Int) < p := by exact_mod_cast Nat.mod_lt v pos
  have low : (0 : Int) ≤ (v % p : Nat) := Int.natCast_nonneg _
  have posi : (0 : Int) < p := by exact_mod_cast pos
  apply Int.ediv_emod_unique posi |>.mpr
  by_cases h : v % p = 0
  · simp only [h, ↓reduceIte]
    rw [h] at parts
    refine ⟨?_, by omega, posi⟩
    rw [Int.mul_neg]
    omega
  · simp only [h, ↓reduceIte]
    have some : (0 : Int) < (v % p : Nat) := by omega
    refine ⟨?_, by omega, by omega⟩
    rw [Int.mul_sub, Int.mul_neg, Int.mul_one]
    omega

/-- With the rounding of the standard, `wide_rounded` gives the nearest number, and the even one at a tie. -/
theorem rounded_even (w : Wide) (hw : w.Words) (down : Nat) (isBelow : Bool)
    (room : w.value < 3138550867693340381917894711603833208051177722232017256448) :
    signed isBelow (rounded w down isBelow .nearest).value = roundEven (signed isBelow w.value) down ∧
      (rounded w down isBelow .nearest).Words := by
  obtain ⟨value, words, half, sticky, above, tie, none⟩ := shifted_state w hw down
  have pos : 0 < 2 ^ down := Nat.two_pow_pos down
  have less : w.value / 2 ^ down ≤ w.value := Nat.div_le_self _ _
  have bit := low_bit (shifted w down).wide
  have step := next_value (shifted w down).wide
    (if (shifted w down).half = 1 ∧ ((shifted w down).sticky = 1 ∨ (shifted w down).wide.a % 2 = 1) then 1 else 0)
    words (by split <;> omega) (room_of _ words (by omega))
  have parts := negative_parts w.value (2 ^ down) pos
  simp only [rounded]
  refine ⟨?_, step.2⟩
  rw [step.1, value]
  rw [bit, value] at *
  unfold roundEven signed
  have rest := Nat.mod_lt w.value pos
  cases isBelow with
  | false =>
    simp only [Bool.false_eq_true, ↓reduceIte]
    have e1 : ((w.value : Int) / ((2 ^ down : Nat) : Int)) = ((w.value / 2 ^ down : Nat) : Int) := rfl
    have e2 : ((w.value : Int) % ((2 ^ down : Nat) : Int)) = ((w.value % 2 ^ down : Nat) : Int) := rfl
    rw [e1, e2]
    generalize w.value % 2 ^ down = r at *
    generalize w.value / 2 ^ down = q at *
    generalize 2 ^ down = p at *
    split <;> split <;> omega
  | true =>
    simp only [↓reduceIte]
    rw [parts.1, parts.2]
    generalize w.value % 2 ^ down = r at *
    generalize w.value / 2 ^ down = q at *
    generalize 2 ^ down = p at *
    by_cases h : r = 0 <;> simp only [h, ↓reduceIte] <;> split <;> split <;> omega

/-- With `fixed_truncate`, `wide_rounded` gives the number that the cut of the bits gives. -/
theorem rounded_down (w : Wide) (hw : w.Words) (down : Nat) (isBelow : Bool)
    (room : w.value < 3138550867693340381917894711603833208051177722232017256448) :
    signed isBelow (rounded w down isBelow .down).value = roundDown (signed isBelow w.value) down ∧
      (rounded w down isBelow .down).Words := by
  obtain ⟨value, words, half, sticky, above, tie, none⟩ := shifted_state w hw down
  have pos : 0 < 2 ^ down := Nat.two_pow_pos down
  have less : w.value / 2 ^ down ≤ w.value := Nat.div_le_self _ _
  have step := next_value (shifted w down).wide
    (if isBelow = true ∧ ((shifted w down).half = 1 ∨ (shifted w down).sticky = 1) then 1 else 0)
    words (by split <;> omega) (room_of _ words (by omega))
  have parts := negative_parts w.value (2 ^ down) pos
  simp only [rounded]
  refine ⟨?_, step.2⟩
  rw [step.1, value]
  unfold roundDown signed
  cases isBelow with
  | false => simp
  | true =>
    simp only [↓reduceIte, true_and]
    rw [parts.1]
    generalize w.value % 2 ^ down = r at *
    generalize w.value / 2 ^ down = q at *
    by_cases h : r = 0 <;> simp only [h, ↓reduceIte] <;> split <;> omega

/-- `wide_rounded` gives the round of the call. -/
theorem rounded_by (w : Wide) (hw : w.Words) (down : Nat) (isBelow : Bool) (style : Style)
    (room : w.value < 3138550867693340381917894711603833208051177722232017256448) :
    signed isBelow (rounded w down isBelow style).value = roundBy style (signed isBelow w.value) down ∧
      (rounded w down isBelow style).Words := by
  cases style with
  | nearest => exact rounded_even w hw down isBelow room
  | down => exact rounded_down w hw down isBelow room
  | zero =>
    obtain ⟨value, words, _⟩ := shifted_state w hw down
    have less : w.value / 2 ^ down ≤ w.value := Nat.div_le_self _ _
    have step := next_value (shifted w down).wide 0 words (by omega) (room_of _ words (by omega))
    simp only [rounded]
    refine ⟨?_, step.2⟩
    rw [step.1, value, Nat.add_zero]
    have cast : ((w.value / 2 ^ down : Nat) : Int) = (w.value : Int).tdiv ((2 ^ down : Nat) : Int) := rfl
    cases isBelow
    · simp only [signed, roundBy, quotientBy, Bool.false_eq_true, ↓reduceIte]; exact cast
    · simp only [signed, roundBy, quotientBy, ↓reduceIte]; rw [Int.neg_tdiv, cast]
  | up =>
    obtain ⟨value, words, half, sticky, above, tie, none⟩ := shifted_state w hw down
    have pos : 0 < 2 ^ down := Nat.two_pow_pos down
    have less : w.value / 2 ^ down ≤ w.value := Nat.div_le_self _ _
    have step := next_value (shifted w down).wide
      (if isBelow = false ∧ ((shifted w down).half = 1 ∨ (shifted w down).sticky = 1) then 1 else 0)
      words (by split <;> omega) (room_of _ words (by omega))
    have parts := negative_parts w.value (2 ^ down) pos
    have rest := Nat.mod_lt w.value pos
    have e1 : ((w.value : Int) / ((2 ^ down : Nat) : Int)) = ((w.value / 2 ^ down : Nat) : Int) := rfl
    have e2 : ((w.value : Int) % ((2 ^ down : Nat) : Int)) = ((w.value % 2 ^ down : Nat) : Int) := rfl
    simp only [rounded]
    refine ⟨?_, step.2⟩
    rw [step.1, value]
    unfold roundBy quotientBy signed
    cases isBelow with
    | false =>
      simp only [Bool.false_eq_true, ↓reduceIte, true_and]
      rw [e1, e2]
      generalize w.value % 2 ^ down = r at *
      generalize w.value / 2 ^ down = q at *
      split <;> split <;> omega
    | true =>
      simp only [↓reduceIte, reduceCtorEq, false_and, Nat.add_zero]
      rw [parts.1, parts.2]
      generalize w.value % 2 ^ down = r at *
      generalize w.value / 2 ^ down = q at *
      generalize 2 ^ down = p at *
      by_cases h : r = 0 <;> simp only [h, ↓reduceIte] <;> split <;> omega
  | halfUp =>
    obtain ⟨value, words, half, sticky, above, tie, none⟩ := shifted_state w hw down
    have pos : 0 < 2 ^ down := Nat.two_pow_pos down
    have less : w.value / 2 ^ down ≤ w.value := Nat.div_le_self _ _
    have step := next_value (shifted w down).wide
      (if (shifted w down).half = 1 ∧ ((shifted w down).sticky = 1 ∨ isBelow = false) then 1 else 0)
      words (by split <;> omega) (room_of _ words (by omega))
    have parts := negative_parts w.value (2 ^ down) pos
    have rest := Nat.mod_lt w.value pos
    have e1 : ((w.value : Int) / ((2 ^ down : Nat) : Int)) = ((w.value / 2 ^ down : Nat) : Int) := rfl
    have e2 : ((w.value : Int) % ((2 ^ down : Nat) : Int)) = ((w.value % 2 ^ down : Nat) : Int) := rfl
    simp only [rounded]
    refine ⟨?_, step.2⟩
    rw [step.1, value]
    unfold roundBy quotientBy signed
    cases isBelow with
    | false =>
      simp only [Bool.false_eq_true, ↓reduceIte, or_true, and_true]
      rw [e1, e2]
      generalize w.value % 2 ^ down = r at *
      generalize w.value / 2 ^ down = q at *
      generalize 2 ^ down = p at *
      split <;> split <;> omega
    | true =>
      simp only [↓reduceIte, reduceCtorEq, or_false]
      rw [parts.1, parts.2]
      generalize w.value % 2 ^ down = r at *
      generalize w.value / 2 ^ down = q at *
      generalize 2 ^ down = p at *
      by_cases h : r = 0 <;> simp only [h, ↓reduceIte] <;> split <;> split <;> omega

end Fparith
