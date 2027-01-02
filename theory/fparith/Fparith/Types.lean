import Fparith.Operations

/-!
# fparith, the types and their products

- `product_in_form`. The product of two forms lies in the form that adds their bits, whole. Thus 16.16 by 2.30 is 18.46.
- `brought`, `brought_standard`. `fparith_brought` gives the `resize` of the standard for a number of 64 bits, in each
  round.
-/

namespace Fparith

/-- A number of a form of `bits` bits. -/
def InForm (n : Int) (bits : Nat) : Prop := -(2 ^ (bits - 1) : Nat) ≤ n ∧ n ≤ (2 ^ (bits - 1) : Nat) - 1

/-- The product of a number of `a` bits and one of `b` bits is a number of `a + b` bits. -/
theorem product_in_form (x y : Int) (a b : Nat) (ha : 2 ≤ a) (hb : 2 ≤ b) (hx : InForm x a) (hy : InForm y b) :
    InForm (x * y) (a + b) := by
  obtain ⟨xl, xh⟩ := hx
  obtain ⟨yl, yh⟩ := hy
  have size : (x * y).natAbs ≤ 2 ^ (a - 1) * 2 ^ (b - 1) := by
    rw [Int.natAbs_mul]; exact Nat.mul_le_mul (by omega) (by omega)
  have less : 2 ^ (a + b - 1) = 2 * (2 ^ (a - 1) * 2 ^ (b - 1)) := by
    rw [← Nat.pow_add, ← Nat.pow_succ', show (a - 1 + (b - 1)).succ = a + b - 1 by omega]
  have pos : 0 < 2 ^ (a - 1) * 2 ^ (b - 1) := Nat.mul_pos (Nat.two_pow_pos _) (Nat.two_pow_pos _)
  unfold InForm
  rw [less]
  generalize 2 ^ (a - 1) * 2 ^ (b - 1) = p at *
  exact ⟨by omega, by omega⟩

/-- `fparith_brought`. The shift of a number with a sign rounds down, as the assert of `fparith.c` asks. -/
def brought (n : Int) (part : Nat) (to : Form) (style : Style) (wraps : Bool) : Int :=
  let step : Int := (2 ^ (part - to.part) : Nat)
  let down := n / step
  let left := n % step
  let up := match style with
    | .nearest => if left * 2 > step ∨ (left * 2 = step ∧ down % 2 = 1) then 1 else 0
    | .down => 0
    | .zero => if left ≠ 0 ∧ n < 0 then 1 else 0
    | .up => if left ≠ 0 then 1 else 0
    | .halfUp => if left * 2 > step ∨ left * 2 = step then 1 else 0
  let rounded := down + up
  let most : Int := (2 ^ (to.whole + to.part - 1) : Nat) - 1
  if wraps then wrapped rounded (to.whole + to.part)
  else if rounded > most then most else if rounded < -most - 1 then -most - 1 else rounded

/-- The quotient toward 0 from the quotient down and its rest. -/
theorem tdiv_parts (n : Int) (d : Nat) (pos : 0 < d) :
    n.tdiv d = n / d + if n % d ≠ 0 ∧ n < 0 then 1 else 0 := by
  rcases Int.le_total 0 n with up | down
  · rw [Int.tdiv_eq_ediv_of_nonneg up, ite_eq_right (by omega), Int.add_zero]
  · obtain ⟨m, hm⟩ := Int.eq_ofNat_of_zero_le (show 0 ≤ -n by omega)
    have e : n = -(m : Int) := by omega
    have parts := negative_parts m d pos
    have cast : ((m : Int)).tdiv (d : Int) = ((m / d : Nat) : Int) := rfl
    have rest := Nat.mod_lt m pos
    rw [e, Int.neg_tdiv, cast, parts.1, parts.2]
    by_cases none : m % d = 0
    · rw [ite_eq_left none, ite_eq_left none, ite_eq_right (by omega), Int.add_zero]
    · have some : 0 < m := by
        rcases Nat.eq_zero_or_pos m with z | z
        · rw [z, Nat.zero_mod] at none; exact absurd rfl none
        · exact z
      rw [ite_eq_right none, ite_eq_right none, ite_eq_left (by omega)]
      omega

/-- `fparith_brought` gives the `resize` of the standard. -/
theorem brought_standard (n : Int) (part : Nat) (to : Form) (finer : to.part ≤ part) (style : Style) (wraps : Bool) :
    brought n part to style wraps = resize n part to style wraps := by
  have none : to.part - part = 0 := by omega
  have pos := Nat.two_pow_pos (part - to.part)
  have zero := tdiv_parts n (2 ^ (part - to.part)) pos
  have round : n / ((2 ^ (part - to.part) : Nat) : Int) + (match style with
      | .nearest => if n % ((2 ^ (part - to.part) : Nat) : Int) * 2 > ((2 ^ (part - to.part) : Nat) : Int) ∨
          (n % ((2 ^ (part - to.part) : Nat) : Int) * 2 = ((2 ^ (part - to.part) : Nat) : Int) ∧
            n / ((2 ^ (part - to.part) : Nat) : Int) % 2 = 1) then 1 else 0
      | .down => 0
      | .zero => if n % ((2 ^ (part - to.part) : Nat) : Int) ≠ 0 ∧ n < 0 then 1 else 0
      | .up => if n % ((2 ^ (part - to.part) : Nat) : Int) ≠ 0 then 1 else 0
      | .halfUp => if n % ((2 ^ (part - to.part) : Nat) : Int) * 2 > ((2 ^ (part - to.part) : Nat) : Int) ∨
          n % ((2 ^ (part - to.part) : Nat) : Int) * 2 = ((2 ^ (part - to.part) : Nat) : Int) then 1 else 0) =
      roundBy style n (part - to.part) := by
    unfold roundBy quotientBy
    cases style with
    | zero => exact zero.symm
    | down => simp only [Int.add_zero]
    | nearest => simp only; split <;> split <;> omega
    | up => simp only; split <;> omega
    | halfUp => simp only; split <;> split <;> omega
  unfold brought resize
  simp only [none, Nat.pow_zero, Int.natCast_one, Int.mul_one]
  rw [round]
  cases wraps
  · simp only [Bool.false_eq_true, ↓reduceIte]
    unfold saturated
    generalize ((2 ^ (to.whole + to.part - 1) : Nat) : Int) = m
    (repeat' split) <;> omega
  · simp only [↓reduceIte]

end Fparith
