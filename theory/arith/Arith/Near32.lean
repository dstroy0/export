import Arith.F32
import Arith.Remainder

/-!
# arith, the rounding of a value that a float does not hold

`Near.lean` covers the rounding of a rational to a double. This file has the same theorems for a float, whose last bit
lies 23 below its top bit, and at the power -149 at least. `NarrowBound.lean` takes them for the narrowing of a double.

- `quantum`. The power of the last bit of a float at the size of a rational.
- `roundMagnitude_near`. `roundMagnitude` of `binary32` gives a whole multiple of `2 ^ quantum`, at most half a step
  from the rational.
- `round_near`, `near_abs`. `round` of a rational other than 0, at most the greatest finite float in size, gives finite
  bits, and lies within half a step of the rational.
- `quantum_pow`. The step at a rational above 0 is at most its size times `2 ^ -23`, plus `2 ^ -149`.
-/

namespace Arith.Near32

open Arith Arith.Exact
open Arith.Near (half_eq magnitude magnitude_pos sign_magnitude)

/-- The power of the last bit of a float at the size of `a`: 23 below the top bit of `a`, and -149 at least. -/
def quantum (a : Rat) : Int := max (floorLog2 a - 23) (-149)

/-- `roundMagnitude` of a rational `a` above 0 gives a whole multiple `m` of `2 ^ quantum a`, with `m` at most
`2 ^ 24`. The multiple lies at most half a step from `a`. The significand lies below `2 ^ 24` and is normal, or it is
at the power -149. The power is the quantum, or one above it where the multiple carries to `2 ^ 24`. -/
theorem roundMagnitude_near (a : Rat) (ha : 0 < a) :
    ∃ m : Nat,
      (((binary32.roundMagnitude a).1 : Nat) : Rat) * pow2 (binary32.roundMagnitude a).2 =
        (m : Rat) * pow2 (quantum a) ∧
      m ≤ 2 ^ 24 ∧ (m : Rat) - 1 / 2 ≤ a * pow2 (-quantum a) ∧ a * pow2 (-quantum a) ≤ (m : Rat) + 1 / 2 ∧
      (binary32.roundMagnitude a).1 < 2 ^ 24 ∧ -149 ≤ (binary32.roundMagnitude a).2 ∧
      (2 ^ 23 ≤ (binary32.roundMagnitude a).1 ∨ (binary32.roundMagnitude a).2 = -149) ∧
      ((binary32.roundMagnitude a).2 = quantum a ∨
        ((binary32.roundMagnitude a).2 = quantum a + 1 ∧ m = 2 ^ 24)) := by
  obtain ⟨lo, hi⟩ := floorLog2_bounds a ha
  have e_ge : floorLog2 a - 23 ≤ quantum a := by unfold quantum; omega
  have e_low : -149 ≤ quantum a := by unfold quantum; omega
  have e_cases : quantum a = floorLog2 a - 23 ∨ quantum a = -149 := by unfold quantum; omega
  have s_pos : 0 < a * pow2 (-quantum a) := Rat.mul_pos ha (pow2_pos _)
  have s_lt : a * pow2 (-quantum a) < pow2 24 := by
    have step : a * pow2 (-quantum a) < pow2 (floorLog2 a + 1) * pow2 (-quantum a) :=
      Rat.mul_lt_mul_of_pos_right hi (pow2_pos _)
    rw [← pow2_add] at step
    exact rat_lt_of_lt_of_le step (pow2_le_pow2 (by omega))
  have s_ge : quantum a = floorLog2 a - 23 → pow2 23 ≤ a * pow2 (-quantum a) := by
    intro h
    have step : pow2 (floorLog2 a) * pow2 (-quantum a) ≤ a * pow2 (-quantum a) :=
      Rat.mul_le_mul_of_nonneg_right lo (Rat.le_of_lt (pow2_pos _))
    rw [← pow2_add, show floorLog2 a + -quantum a = 23 by omega] at step
    exact step
  have p24 : pow2 24 = (((2 ^ 24 : Nat) : Int) : Rat) := by
    rw [show (24 : Int) = ((24 : Nat) : Int) from rfl, pow2_natCast, Rat.intCast_natCast]
  have p23 : pow2 23 = (((2 ^ 23 : Nat) : Int) : Rat) := by
    rw [show (23 : Int) = ((23 : Nat) : Int) from rfl, pow2_natCast, Rat.intCast_natCast]
  unfold Format.roundMagnitude
  simp only [Exact32.fractionBits, Exact32.minScale, Nat.reduceAdd]
  rw [show max (floorLog2 a - ((23 : Nat) : Int)) (-149) = quantum a from rfl]
  generalize a * pow2 (-quantum a) = s at s_pos s_lt s_ge ⊢
  have f_nonneg : 0 ≤ s.floor := Rat.le_floor_iff.mpr (by rw [Rat.intCast_ofNat]; exact Rat.le_of_lt s_pos)
  have f1 := Rat.floor_le s
  have f2 := Rat.lt_floor_add_one s
  rw [Rat.intCast_add, Rat.intCast_one] at f2
  have n_cast : ((s.floor.toNat : Nat) : Rat) = (s.floor : Rat) := by
    rw [← Rat.intCast_natCast, Int.toNat_of_nonneg f_nonneg]
  have n_lt : s.floor.toNat < 2 ^ 24 := by
    have : s.floor < ((2 ^ 24 : Nat) : Int) := Rat.intCast_lt_intCast.mp (rat_lt_of_le_of_lt f1 (p24 ▸ s_lt))
    omega
  have n_ge : quantum a = floorLog2 a - 23 → 2 ^ 23 ≤ s.floor.toNat := by
    intro h
    have : ((2 ^ 23 : Nat) : Int) ≤ s.floor := Rat.le_floor_iff.mpr (p23 ▸ s_ge h)
    omega
  rw [← n_cast] at f1 f2
  generalize s.floor.toNat = n at f1 f2 n_lt n_ge
  have two : (1 / 2 : Rat) + 1 / 2 = 1 := by grind
  have half := pow2_pos (-1)
  rw [half_eq] at half
  have one_cast : ((n + 1 : Nat) : Rat) = (n : Rat) + 1 := by rw [Rat.natCast_add]; rfl
  have carry_value : ((2 ^ 23 : Nat) : Rat) * pow2 (quantum a + 1) = ((2 ^ 24 : Nat) : Rat) * pow2 (quantum a) := by
    rw [pow2_succ, show ((2 ^ 24 : Nat) : Rat) = ((2 ^ 23 : Nat) : Rat) * 2 by
      rw [show (2 ^ 24 : Nat) = 2 ^ 23 * 2 from rfl, Rat.natCast_mul]; rfl]
    grind
  by_cases up : 1 / 2 < s - (n : Rat) ∨ (s - (n : Rat) = 1 / 2 ∧ n % 2 = 1)
  · rw [ite_eq_left up]
    have rest_ge : 1 / 2 ≤ s - (n : Rat) := by
      rcases up with h | h
      · exact Rat.le_of_lt h
      · rw [h.1]
        exact Rat.le_refl
    have m_le : n + 1 ≤ 2 ^ 24 := by omega
    by_cases carry : n + 1 = 2 ^ 24
    · rw [ite_eq_left carry]
      dsimp only
      refine ⟨n + 1, ?_, m_le, ?_, ?_, show 2 ^ 23 < 2 ^ 24 by decide, by omega, Or.inl (Nat.le_refl _),
        Or.inr ⟨rfl, carry⟩⟩
      · rw [carry]
        exact carry_value
      · rw [one_cast]
        generalize (1 / 2 : Rat) = h at two half rest_ge ⊢
        grind
      · rw [one_cast]
        generalize (1 / 2 : Rat) = h at two half f2 ⊢
        grind
    · rw [ite_eq_right carry]
      dsimp only
      refine ⟨n + 1, rfl, m_le, ?_, ?_, by omega, e_low, ?_, Or.inl rfl⟩
      · rw [one_cast]
        generalize (1 / 2 : Rat) = h at two half rest_ge ⊢
        grind
      · rw [one_cast]
        generalize (1 / 2 : Rat) = h at two half f2 ⊢
        grind
      · rcases e_cases with h | h
        · exact Or.inl (by have := n_ge h; omega)
        · exact Or.inr h
  · rw [ite_eq_right up]
    have rest_le : s - (n : Rat) ≤ 1 / 2 := by
      by_cases h : 1 / 2 < s - (n : Rat)
      · exact absurd (Or.inl h) up
      · exact Rat.not_lt.mp h
    have no_carry : n ≠ 2 ^ 24 := by omega
    rw [ite_eq_right no_carry]
    dsimp only
    refine ⟨n, rfl, by omega, ?_, ?_, n_lt, e_low, ?_, Or.inl rfl⟩
    · generalize (1 / 2 : Rat) = h at two half f1 ⊢
      grind
    · generalize (1 / 2 : Rat) = h at two half rest_le ⊢
      grind
    · rcases e_cases with h | h
      · exact Or.inl (n_ge h)
      · exact Or.inr h

/-- The greatest finite float: the significand `2 ^ 24 - 1` at the power 104. -/
def greatest : Rat := ((2 ^ 24 - 1 : Nat) : Rat) * pow2 104

/-- The greatest finite float lies below `2 ^ 128`. -/
theorem greatest_lt : greatest < pow2 128 := by
  unfold greatest
  have step : ((2 ^ 24 - 1 : Nat) : Rat) < pow2 24 := by
    rw [show (24 : Int) = ((24 : Nat) : Int) from rfl, pow2_natCast]
    exact Rat.natCast_lt_natCast.mpr (by decide)
  have := Rat.mul_lt_mul_of_pos_right step (pow2_pos 104)
  rw [← pow2_add] at this
  exact this

/-- The quantum of a rational above 0 and at most the greatest finite float is at most 104. -/
theorem quantum_le (a : Rat) (ha : 0 < a) (big : a ≤ greatest) : quantum a ≤ 104 := by
  obtain ⟨lo, -⟩ := floorLog2_bounds a ha
  have := pow2_lt_iff.mp (rat_lt_of_le_of_lt lo (rat_lt_of_le_of_lt big greatest_lt))
  unfold quantum
  omega

/-- `round` of a rational `q` other than 0, at most the greatest finite float in size, gives finite bits below
`2 ^ 32`. Their value is the sign of `q` times a whole multiple `m` of `2 ^ quantum`, at most half a step from the
magnitude of `q`. -/
theorem round_near (q : Rat) (hq : q ≠ 0) (big : magnitude q ≤ greatest) :
    binary32.finite (binary32.round q) = true ∧ binary32.round q < 2 ^ 32 ∧
      ∃ m : Nat, binary32.value (binary32.round q) =
          signOf (decide (q < 0)) * (m : Rat) * pow2 (quantum (magnitude q)) ∧ m ≤ 2 ^ 24 ∧
        (m : Rat) - 1 / 2 ≤ magnitude q * pow2 (-quantum (magnitude q)) ∧
        magnitude q * pow2 (-quantum (magnitude q)) ≤ (m : Rat) + 1 / 2 := by
  have apos := magnitude_pos q hq
  obtain ⟨m, hval, hm, near1, near2, r24, rlow, rnormal, rcase⟩ := roundMagnitude_near (magnitude q) apos
  have qle := quantum_le (magnitude q) apos big
  have rhigh : (binary32.roundMagnitude (magnitude q)).2 ≤ 104 := by
    rcases rcase with h | ⟨h, hm2⟩
    · omega
    · by_cases top : quantum (magnitude q) = 104
      · exfalso
        have scaled_le : magnitude q * pow2 (-quantum (magnitude q)) ≤ ((2 ^ 24 - 1 : Nat) : Rat) := by
          have := Rat.mul_le_mul_of_nonneg_right big (Rat.le_of_lt (pow2_pos (-quantum (magnitude q))))
          unfold greatest at this
          rw [top, Rat.mul_assoc, ← pow2_add, show (104 : Int) + -104 = 0 from rfl, pow2_zero, Rat.mul_one] at this
          rw [top]
          exact this
        rw [hm2] at near1
        have gap : ((2 ^ 24 : Nat) : Rat) = ((2 ^ 24 - 1 : Nat) : Rat) + 1 := by
          rw [show (2 ^ 24 : Nat) = (2 ^ 24 - 1) + 1 from rfl, Rat.natCast_add]
          rfl
        rw [gap] at near1
        have two : (1 / 2 : Rat) + 1 / 2 = 1 := by grind
        have half := pow2_pos (-1)
        rw [half_eq] at half
        generalize (1 / 2 : Rat) = h at two half near1
        grind
      · omega
  obtain ⟨efin, -, eval, ebound⟩ := Exact32.encode_value (decide (q < 0)) (binary32.roundMagnitude (magnitude q)).1
    (binary32.roundMagnitude (magnitude q)).2 r24 rlow rhigh rnormal
  have unfolded : binary32.round q =
      binary32.encode (decide (q < 0)) (binary32.roundMagnitude (magnitude q)).1
        (binary32.roundMagnitude (magnitude q)).2 := by
    unfold Format.round
    rw [ite_eq_right hq]
    rfl
  rw [unfolded]
  refine ⟨efin, ebound, m, ?_, hm, near1, near2⟩
  rw [eval, Rat.mul_assoc, hval, ← Rat.mul_assoc]

/-- `2 ^ 127` lies at or below the greatest finite float. -/
theorem pow127_le : pow2 127 ≤ greatest := by
  unfold greatest
  have step : pow2 23 ≤ ((2 ^ 24 - 1 : Nat) : Rat) := by
    rw [show (23 : Int) = ((23 : Nat) : Int) from rfl, pow2_natCast]
    exact Rat.natCast_le_natCast.mpr (by decide)
  have := Rat.mul_le_mul_of_nonneg_right step (Rat.le_of_lt (pow2_pos 104))
  rw [← pow2_add] at this
  exact this

/-- `round` of a rational other than 0, at most the greatest finite float in size, lies within half a step of it.
The step is `2 ^ quantum` at the size of the rational. -/
theorem near_abs (q : Rat) (hq : q ≠ 0) (big : magnitude q ≤ greatest) :
    2 * (binary32.value (binary32.round q) - q) ≤ pow2 (quantum (magnitude q)) ∧
      2 * (q - binary32.value (binary32.round q)) ≤ pow2 (quantum (magnitude q)) := by
  obtain ⟨-, -, m, val, -, lo, hi⟩ := round_near q hq big
  rw [val]
  generalize quantum (magnitude q) = Q at lo hi ⊢
  have inv : magnitude q * pow2 (-Q) * pow2 Q = magnitude q := by
    rw [Rat.mul_assoc, Rat.mul_comm (pow2 (-Q)), pow2_mul_neg, Rat.mul_one]
  have Rpos := pow2_pos Q
  have two : (1 / 2 : Rat) + 1 / 2 = 1 := by grind
  have lo2 : 2 * (m : Rat) - 1 ≤ 2 * (magnitude q * pow2 (-Q)) := by
    generalize (1 / 2 : Rat) = h at two lo
    grind
  have hi2 : 2 * (magnitude q * pow2 (-Q)) ≤ 2 * (m : Rat) + 1 := by
    generalize (1 / 2 : Rat) = h at two hi
    grind
  have lo3 := Rat.mul_le_mul_of_nonneg_right lo2 (Rat.le_of_lt Rpos)
  have hi3 := Rat.mul_le_mul_of_nonneg_right hi2 (Rat.le_of_lt Rpos)
  rw [Rat.mul_assoc 2 (magnitude q * pow2 (-Q)), inv] at lo3 hi3
  unfold magnitude at lo3 hi3
  unfold signOf
  by_cases neg : q < 0
  · simp only [neg, ↓reduceIte, decide_true] at lo3 hi3 ⊢
    constructor <;> grind
  · simp only [neg, ↓reduceIte, decide_false, Bool.false_eq_true] at lo3 hi3 ⊢
    constructor <;> grind

/-- The step at a rational `a` above 0 is at most `a * 2 ^ -23 + 2 ^ -149`. -/
theorem quantum_pow (a : Rat) (ha : 0 < a) : pow2 (quantum a) ≤ a * pow2 (-23) + pow2 (-149) := by
  have b := (floorLog2_bounds a ha).1
  have p23 := pow2_pos (-23)
  have p149 := pow2_pos (-149)
  have ap : 0 ≤ a * pow2 (-23) := Rat.mul_nonneg (Rat.le_of_lt ha) (Rat.le_of_lt p23)
  unfold quantum
  by_cases h : -149 ≤ floorLog2 a - 23
  · rw [Int.max_eq_left h, show floorLog2 a - 23 = floorLog2 a + -23 by omega, pow2_add]
    have := Rat.mul_le_mul_of_nonneg_right b (Rat.le_of_lt p23)
    grind
  · rw [Int.max_eq_right (by omega)]
    grind

end Arith.Near32
