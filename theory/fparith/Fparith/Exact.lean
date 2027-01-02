import Fparith.Operations

/-!
# fparith, the exact products and their one round

`fparith_exact.h` holds a product of two numbers, and the sum of two products, as a magnitude of two words and a sign.
Each definition here has the steps of the C function of its name.

- `exactProduct_number`, `exactMinus_number`, `exactSum_number`. The product, its minus and the sum are whole.
- `exactRounded_value`. The round of a quotient from its rest, kept inside 64 bits.
- `exactShifted_value`, `exactDivided_value`. The quotient by a power of 2, and by a number.
- `scaled_standard`, `dot_standard`, `cross_standard`, `dotThree_standard`, `ratio_standard`, `dotOver_standard`,
  `crossOver_standard`, `inverse_standard`. Each operation is the exact number with one round.
- `order_standard`. The order of two products, for all numbers of 64 bits.
- `unwound_standard`. The turn nearest to another one, by whole rounds.
-/

namespace Fparith

/-- `FparithExact`. -/
structure Exact where
  low : Nat
  high : Nat
  isBelow : Bool

/-- The magnitude that the two words make. -/
def Exact.size (e : Exact) : Nat := e.low + 18446744073709551616 * e.high

/-- Each word is a word of 64 bits. -/
def Exact.Words (e : Exact) : Prop := e.low < 18446744073709551616 ∧ e.high < 18446744073709551616

/-- The number with its sign. -/
def Exact.number (e : Exact) : Int := signed e.isBelow e.size

/-- `fparith_exact_product`. -/
def exactProduct (x y : Int) : Exact :=
  ⟨(product x.natAbs y.natAbs).a, (product x.natAbs y.natAbs).b, decide (x < 0) != decide (y < 0)⟩

/-- `fparith_exact_minus`. -/
def exactMinus (e : Exact) : Exact := ⟨e.low, e.high, !e.isBelow⟩

/-- `fparith_exact_less`. -/
def exactLess (x y : Exact) : Bool := decide (x.high < y.high ∨ (x.high = y.high ∧ x.low < y.low))

/-- `fparith_exact_sum`. -/
def exactSum (x y : Exact) : Exact :=
  if x.isBelow = y.isBelow then
    ⟨word (x.low + y.low), word (x.high + y.high + if word (x.low + y.low) < x.low then 1 else 0), x.isBelow⟩
  else
    let most := if exactLess x y then y else x
    let least := if exactLess x y then x else y
    ⟨wordLess most.low least.low,
      wordLess (wordLess most.high least.high) (if most.low < least.low then 1 else 0), most.isBelow⟩

/-- The product is whole. -/
theorem exactProduct_number (x y : Int) (hx : Number x) (hy : Number y) :
    (exactProduct x y).number = x * y ∧ (exactProduct x y).Words ∧
      (exactProduct x y).size = x.natAbs * y.natAbs := by
  obtain ⟨xl, xh⟩ := hx
  obtain ⟨yl, yh⟩ := hy
  obtain ⟨value, ha, hb, _⟩ := product_value x.natAbs y.natAbs (by omega) (by omega)
  have size : (exactProduct x y).size = x.natAbs * y.natAbs := by
    rw [← value]; simp only [exactProduct, Exact.size, Wide.value, product]; omega
  refine ⟨?_, ⟨ha, hb⟩, size⟩
  rw [Exact.number, size]
  exact signed_product x y

/-- The size of a product of two numbers inside `2 ^ k` and `2 ^ j`. -/
theorem product_size (x y : Int) (p q : Nat) (hx : x.natAbs ≤ p) (hy : y.natAbs ≤ q) :
    x.natAbs * y.natAbs ≤ p * q := Nat.mul_le_mul hx hy

/-- The other sign. -/
theorem exactMinus_number (e : Exact) : (exactMinus e).number = -e.number := by
  cases h : e.isBelow <;> simp [exactMinus, Exact.number, Exact.size, signed, h]

/-- The sum of two magnitudes with their signs is whole, where it has room in two words. -/
theorem exactSum_number (x y : Exact) (hx : x.Words) (hy : y.Words)
    (room : x.size + y.size < 340282366920938463463374607431768211456) :
    (exactSum x y).number = x.number + y.number ∧ (exactSum x y).Words ∧ (exactSum x y).size ≤ x.size + y.size := by
  obtain ⟨xl, xh, xb⟩ := x
  obtain ⟨yl, yh, yb⟩ := y
  obtain ⟨h1, h2⟩ := hx
  obtain ⟨h3, h4⟩ := hy
  simp only at h1 h2 h3 h4
  simp only [Exact.size] at room
  by_cases same : xb = yb
  · subst same
    simp only [exactSum, ↓reduceIte, Exact.number, Exact.size, Exact.Words, word]
    by_cases carry : (xl + yl) % 18446744073709551616 < xl <;> simp only [carry, ↓reduceIte] <;>
      cases xb <;> simp only [signed, Bool.false_eq_true, ↓reduceIte] <;> omega
  · simp only [exactSum, same, ↓reduceIte, exactLess]
    by_cases order : xh < yh ∨ xh = yh ∧ xl < yl
    · simp only [order, decide_true, ↓reduceIte, Exact.number, Exact.size, Exact.Words, wordLess, word]
      by_cases borrow : yl < xl <;> simp only [borrow, ↓reduceIte] <;>
        cases xb <;> cases yb <;> simp only [signed, Bool.false_eq_true, ↓reduceIte, not_true_eq_false] at same ⊢ <;>
        omega
    · simp only [order, decide_false, Bool.false_eq_true, ↓reduceIte, Exact.number, Exact.size, Exact.Words, wordLess,
        word]
      by_cases borrow : xl < yl <;> simp only [borrow, ↓reduceIte] <;>
        cases xb <;> cases yb <;> simp only [signed, Bool.false_eq_true, ↓reduceIte, not_true_eq_false] at same ⊢ <;>
        omega

/-- `fparith_exact_rounded`. -/
def exactRounded (over size left step : Nat) (isBelow : Bool) (style : Style) (wraps : Bool) : Int :=
  let twice := word (left * 2)
  let nearest := if twice > step ∨ (twice = step ∧ size % 2 = 1) then 1 else 0
  let cut := if isBelow = true ∧ left ≠ 0 then 1 else 0
  let up := match style with
    | .nearest => nearest
    | .down => cut
    | .zero => 0
    | .up => if isBelow = false ∧ left ≠ 0 then 1 else 0
    | .halfUp => if twice > step ∨ (twice = step ∧ isBelow = false) then 1 else 0
  let most := if isBelow then 9223372036854775808 else 9223372036854775807
  let kept := if (over ≠ 0 ∨ size > most - up) ∧ wraps = false then most else word (size + up)
  toSigned (if isBelow then wordLess 0 kept else kept)

/-- A result kept inside 64 bits: the greatest or the least number past them, or its low bits. -/
def kept (n : Int) (wraps : Bool) : Int := if wraps then wrapped n 64 else saturated n 64

/-- The last step alone, for a round `up` of 0 or 1. -/
theorem kept_value (over size up : Nat) (isBelow wraps : Bool) (hs : size < 18446744073709551616) (hu : up ≤ 1) :
    toSigned (if isBelow then
        wordLess 0 (if (over ≠ 0 ∨ size > (if isBelow then 9223372036854775808 else 9223372036854775807) - up) ∧
          wraps = false then (if isBelow then 9223372036854775808 else 9223372036854775807) else word (size + up))
      else (if (over ≠ 0 ∨ size > (if isBelow then 9223372036854775808 else 9223372036854775807) - up) ∧
          wraps = false then (if isBelow then 9223372036854775808 else 9223372036854775807) else word (size + up))) =
      kept (signed isBelow (over * 18446744073709551616 + size + up)) wraps := by
  have e64 : ((2 ^ 64 : Nat) : Int) = 18446744073709551616 := rfl
  have e63 : ((2 ^ (64 - 1) : Nat) : Int) = 9223372036854775808 := rfl
  unfold kept wrapped saturated toSigned wordLess word signed
  simp only [e64, e63]
  cases isBelow <;> cases wraps <;>
    simp only [Bool.false_eq_true, ↓reduceIte, and_true, and_false, reduceCtorEq] <;>
    (repeat' split) <;> omega

/-- The quotient and the rest of a magnitude that the quotient and the rest made. -/
theorem parts_of (q left step : Nat) (h : left < step) : (q * step + left) / step = q ∧ (q * step + left) % step = left := by
  have pos : 0 < step := by omega
  constructor
  · rw [Nat.mul_comm, Nat.mul_add_div pos, Nat.div_eq_of_lt h, Nat.add_zero]
  · rw [Nat.mul_comm, Nat.mul_add_mod, Nat.mod_eq_of_lt h]

/-- What the round of `fparith_exact_rounded` adds to the magnitude `m`. -/
def roundUp (m left step : Nat) (isBelow : Bool) : Style → Nat
  | .nearest => if left * 2 > step ∨ (left * 2 = step ∧ m % 2 = 1) then 1 else 0
  | .down => if isBelow = true ∧ left ≠ 0 then 1 else 0
  | .zero => 0
  | .up => if isBelow = false ∧ left ≠ 0 then 1 else 0
  | .halfUp => if left * 2 > step ∨ (left * 2 = step ∧ isBelow = false) then 1 else 0

theorem roundUp_le (m left step : Nat) (isBelow : Bool) (style : Style) : roundUp m left step isBelow style ≤ 1 := by
  cases style <;> simp only [roundUp] <;> first | omega | (split <;> omega)

/-- The round of a magnitude with the quotient `m` and the rest `left`. -/
theorem round_parts (m left step : Nat) (isBelow : Bool) (style : Style) (hl : left < step) :
    signed isBelow (m + roundUp m left step isBelow style) =
      quotientBy style (signed isBelow (m * step + left)) step := by
  have pos : 0 < step := by omega
  obtain ⟨q, r⟩ := parts_of m left step hl
  have negative := negative_parts (m * step + left) step pos
  rw [q, r] at negative
  have e1 : (((m * step + left : Nat) : Int) / (step : Int)) = (m : Int) :=
    congrArg (fun n : Nat => (n : Int)) q
  have e2 : (((m * step + left : Nat) : Int) % (step : Int)) = (left : Int) :=
    congrArg (fun n : Nat => (n : Int)) r
  have e3 : (((m * step + left : Nat) : Int).tdiv (step : Int)) = (m : Int) :=
    congrArg (fun n : Nat => (n : Int)) q
  generalize m * step + left = v at *
  cases isBelow with
  | false =>
    cases style with
    | nearest =>
      simp only [signed, quotientBy, roundUp, Bool.false_eq_true, ↓reduceIte]
      rw [e1, e2]
      split <;> split <;> omega
    | down =>
      simp only [signed, quotientBy, roundUp, Bool.false_eq_true, ↓reduceIte, false_and, Nat.add_zero]
      rw [e1]
    | zero =>
      simp only [signed, quotientBy, roundUp, Bool.false_eq_true, ↓reduceIte, Nat.add_zero]
      rw [e3]
    | up =>
      simp only [signed, quotientBy, roundUp, Bool.false_eq_true, ↓reduceIte, true_and]
      rw [e1, e2]
      split <;> split <;> omega
    | halfUp =>
      simp only [signed, quotientBy, roundUp, Bool.false_eq_true, ↓reduceIte, and_true]
      rw [e1, e2]
      split <;> split <;> omega
  | true =>
    cases style with
    | nearest =>
      simp only [signed, quotientBy, roundUp, ↓reduceIte]
      rw [negative.1, negative.2]
      by_cases none : left = 0 <;> simp only [none, ↓reduceIte] <;> split <;> split <;> omega
    | down =>
      simp only [signed, quotientBy, roundUp, ↓reduceIte, true_and]
      rw [negative.1]
      by_cases none : left = 0
      · rw [ite_eq_left none, ite_eq_right (by omega)]; omega
      · rw [ite_eq_right none, ite_eq_left (by omega)]; omega
    | zero =>
      simp only [signed, quotientBy, roundUp, ↓reduceIte, Nat.add_zero]
      rw [Int.neg_tdiv, e3]
    | up =>
      simp only [signed, quotientBy, roundUp, ↓reduceIte, reduceCtorEq, false_and, Nat.add_zero]
      rw [negative.1, negative.2]
      by_cases none : left = 0 <;> simp only [none, ↓reduceIte] <;> split <;> omega
    | halfUp =>
      simp only [signed, quotientBy, roundUp, ↓reduceIte, reduceCtorEq, and_false, or_false]
      rw [negative.1, negative.2]
      by_cases none : left = 0 <;> simp only [none, ↓reduceIte] <;> split <;> split <;> omega

/-- The round of a quotient from its rest, kept inside 64 bits. -/
theorem exactRounded_value (over size left step : Nat) (isBelow : Bool) (style : Style) (wraps : Bool)
    (hs : size < 18446744073709551616) (hl : left < step) (ht : step ≤ 9223372036854775808) :
    exactRounded over size left step isBelow style wraps =
      kept (quotientBy style (signed isBelow ((over * 18446744073709551616 + size) * step + left)) step) wraps := by
  have doubled : word (left * 2) = left * 2 := by simp only [word]; omega
  have even : size % 2 = (over * 18446744073709551616 + size) % 2 := by omega
  have up : (match style with
      | .nearest => if left * 2 > step ∨ (left * 2 = step ∧ size % 2 = 1) then 1 else 0
      | .down => if isBelow = true ∧ left ≠ 0 then 1 else 0
      | .zero => 0
      | .up => if isBelow = false ∧ left ≠ 0 then 1 else 0
      | .halfUp => if left * 2 > step ∨ (left * 2 = step ∧ isBelow = false) then 1 else 0) = roundUp (over * 18446744073709551616 + size) left step isBelow style := by
    cases style <;> simp only [roundUp, even]
  rw [← round_parts _ _ _ _ _ hl]
  unfold exactRounded
  simp only [doubled]
  rw [up]
  exact kept_value over size _ isBelow wraps hs (roundUp_le _ _ _ _ _)

/-- `fparith_exact_shifted`. The or of the two parts of a word is their sum, as no bit is in both. -/
def exactShifted (e : Exact) (shift : Nat) (style : Style) (wraps : Bool) : Int :=
  exactRounded (e.high / 2 ^ shift) (word (word (e.high * 2) * 2 ^ (63 - shift)) + e.low / 2 ^ shift)
    (e.low % 2 ^ shift) (2 ^ shift) e.isBelow style wraps

/-- The word of a quotient by a power of 2, from the two words above and below it. -/
theorem shifted_word (low high shift : Nat) (hl : low < 18446744073709551616) (hs : shift ≤ 63) :
    word (word (high * 2) * 2 ^ (63 - shift)) + low / 2 ^ shift < 18446744073709551616 ∧
      (high / 2 ^ shift * 18446744073709551616 + (word (word (high * 2) * 2 ^ (63 - shift)) + low / 2 ^ shift)) * 2 ^ shift +
        low % 2 ^ shift = low + 18446744073709551616 * high := by
  have whole : 2 ^ shift * 2 ^ (64 - shift) = 18446744073709551616 := by
    rw [← Nat.pow_add, show shift + (64 - shift) = 64 by omega]
  have up : word (word (high * 2) * 2 ^ (63 - shift)) = high % 2 ^ shift * 2 ^ (64 - shift) := by
    have twice : 2 ^ (64 - shift) = 2 * 2 ^ (63 - shift) := by
      rw [← Nat.pow_succ', show (63 - shift).succ = 64 - shift by omega]
    unfold word
    rw [Nat.mod_mul_mod, Nat.mul_assoc, ← twice]
    conv => lhs; rw [← whole]
    exact Nat.mul_mod_mul_right _ _ _
  have pos := Nat.two_pow_pos shift
  have pos2 := Nat.two_pow_pos (64 - shift)
  have rest := Nat.mod_lt high pos
  have parts := Nat.div_add_mod high (2 ^ shift)
  have lows := Nat.div_add_mod low (2 ^ shift)
  have small : low / 2 ^ shift < 2 ^ (64 - shift) := by
    apply Nat.div_lt_of_lt_mul; rw [whole]; exact hl
  rw [up]
  constructor
  · have h : (high % 2 ^ shift + 1) * 2 ^ (64 - shift) ≤ 2 ^ shift * 2 ^ (64 - shift) := Nat.mul_le_mul_right _ rest
    rw [Nat.add_mul, Nat.one_mul, whole] at h
    omega
  · have e1 : high % 2 ^ shift * 2 ^ (64 - shift) * 2 ^ shift = high % 2 ^ shift * 18446744073709551616 := by
      rw [Nat.mul_assoc, Nat.mul_comm (2 ^ (64 - shift)), whole]
    have e2 : high / 2 ^ shift * 18446744073709551616 * 2 ^ shift = 2 ^ shift * (high / 2 ^ shift) * 18446744073709551616 := by
      rw [Nat.mul_right_comm, Nat.mul_comm (high / 2 ^ shift)]
    rw [Nat.add_mul, Nat.add_mul, e1, e2, Nat.mul_comm (low / 2 ^ shift)]
    generalize 2 ^ shift * (high / 2 ^ shift) = h1 at *
    generalize high % 2 ^ shift = h2 at *
    generalize 2 ^ shift * (low / 2 ^ shift) = h3 at *
    generalize low % 2 ^ shift = h4 at *
    omega

/-- The quotient by a power of 2, with the round of the call. -/
theorem exactShifted_value (e : Exact) (he : e.Words) (shift : Nat) (hs : shift ≤ 63) (style : Style) (wraps : Bool) :
    exactShifted e shift style wraps = kept (roundBy style e.number shift) wraps := by
  obtain ⟨small, same⟩ := shifted_word e.low e.high shift he.1 hs
  have step := power_le shift hs
  unfold exactShifted
  rw [exactRounded_value _ _ _ _ _ _ _ small (Nat.mod_lt _ (Nat.two_pow_pos shift)) step, same]
  rfl

/-- The state of the loop of `fparith_exact_long_divided`. -/
structure Long where
  size : Nat
  left : Nat

/-- The loop after `k` bits, from the top of the low word down. -/
def long (low high under : Nat) : Nat → Long
  | 0 => ⟨0, high % under⟩
  | k + 1 =>
    let s := long low high under k
    let left := word (s.left * 2) + low / 2 ^ (63 - k) % 2
    if left ≥ under then ⟨word (s.size * 2) + 1, left - under⟩ else ⟨word (s.size * 2), left⟩

/-- After `k` bits, the quotient and the rest are those of the high rest and the top `k` bits. -/
theorem long_state (low high under : Nat) (hl : low < 18446744073709551616) (pos : 0 < under)
    (hu : under ≤ 9223372036854775808) : ∀ k : Nat, k ≤ 64 →
    (long low high under k).size * under + (long low high under k).left = high % under * 2 ^ k + low / 2 ^ (64 - k) ∧
      (long low high under k).left < under ∧ (long low high under k).size < 2 ^ k
  | 0, _ => by
    have none : low / 2 ^ (64 - 0) = 0 := Nat.div_eq_of_lt hl
    simp only [long, none, Nat.pow_zero, Nat.mul_one, Nat.zero_mul, Nat.zero_add, Nat.add_zero]
    exact ⟨trivial, Nat.mod_lt _ pos, by omega⟩
  | k + 1, h => by
    obtain ⟨parts, rest, small⟩ := long_state low high under hl pos hu k (by omega)
    have bits : low / 2 ^ (64 - k) = low / 2 ^ (63 - k) / 2 := by
      rw [Nat.div_div_eq_div_mul, ← Nat.pow_succ, show (63 - k).succ = 64 - k by omega]
    have next : 64 - (k + 1) = 63 - k := by omega
    have power : 2 ^ (k + 1) = 2 * 2 ^ k := by rw [Nat.pow_succ, Nat.mul_comm]
    have top : 2 ^ k ≤ 2 ^ 63 := Nat.pow_le_pow_right (by decide) (by omega)
    have highs : high % under * (2 * 2 ^ k) = 2 * (high % under * 2 ^ k) := Nat.mul_left_comm _ _ _
    have w1 : word ((long low high under k).left * 2) = (long low high under k).left * 2 := by simp only [word]; omega
    have w2 : word ((long low high under k).size * 2) = (long low high under k).size * 2 := by simp only [word]; omega
    simp only [long]
    rw [w1, w2, next, power, highs]
    rw [bits] at parts
    generalize low / 2 ^ (63 - k) = b at *
    generalize high % under * 2 ^ k = t at *
    generalize (long low high under k).left = l at *
    have twice : ∀ s : Nat, s * 2 * under = 2 * (s * under) := by
      intro s; rw [Nat.mul_right_comm, Nat.mul_comm]
    split
    · simp only
      rw [Nat.add_mul, twice, Nat.one_mul]
      generalize (long low high under k).size * under = su at *
      refine ⟨by omega, by omega, by omega⟩
    · simp only
      rw [twice]
      generalize (long low high under k).size * under = su at *
      refine ⟨by omega, by omega, by omega⟩

/-- `fparith_exact_divided`, with `fparith_exact_long_divided` where the high word is not 0. -/
def exactDivided (e : Exact) (under : Int) (style : Style) (wraps : Bool) : Int :=
  let by_ := under.natAbs
  let isBelow := e.isBelow != decide (under < 0)
  if by_ = 0 then 9223372036854775807
  else if e.high = 0 then exactRounded 0 (e.low / by_) (e.low % by_) by_ isBelow style wraps
  else exactRounded (e.high / by_) (long e.low e.high by_ 64).size (long e.low e.high by_ 64).left by_ isBelow style wraps

/-- The round of `n` over a number with a sign. C takes the sign of the divisor into the number. -/
def quotient (style : Style) (n under : Int) : Int :=
  if under < 0 then quotientBy style (-n) under.natAbs else quotientBy style n under.natAbs

/-- The quotient by a number, with the round of the call. -/
theorem exactDivided_value (e : Exact) (he : e.Words) (under : Int) (hu : Number under) (some : under ≠ 0)
    (style : Style) (wraps : Bool) :
    exactDivided e under style wraps = kept (quotient style e.number under) wraps := by
  obtain ⟨ul, uh⟩ := hu
  have pos : 0 < under.natAbs := by omega
  have most : under.natAbs ≤ 9223372036854775808 := by omega
  have sign : signed (e.isBelow != decide (under < 0)) e.size = if under < 0 then -e.number else e.number := by
    by_cases h : under < 0 <;> cases b : e.isBelow <;> simp [Exact.number, signed, h, b]
  have same : kept (quotientBy style (signed (e.isBelow != decide (under < 0)) e.size) under.natAbs) wraps =
      kept (quotient style e.number under) wraps := by
    rw [sign]; unfold quotient; split <;> rfl
  unfold exactDivided
  simp only
  rw [ite_eq_right (by omega), ← same]
  by_cases one : e.high = 0
  · rw [ite_eq_left one, exactRounded_value _ _ _ _ _ _ _
      (Nat.lt_of_le_of_lt (Nat.div_le_self _ _) he.1) (Nat.mod_lt _ pos) most]
    have whole : (0 * 18446744073709551616 + e.low / under.natAbs) * under.natAbs + e.low % under.natAbs = e.size := by
      rw [Nat.zero_mul, Nat.zero_add, Nat.mul_comm, Nat.div_add_mod, Exact.size, one]; rfl
    rw [whole]
  · obtain ⟨parts, rest, small⟩ := long_state e.low e.high under.natAbs he.1 pos most 64 (by omega)
    rw [ite_eq_right one, exactRounded_value _ _ _ _ _ _ _ small rest most]
    have highs := Nat.div_add_mod e.high under.natAbs
    have whole : (e.high / under.natAbs * 18446744073709551616 + (long e.low e.high under.natAbs 64).size) * under.natAbs +
        (long e.low e.high under.natAbs 64).left = e.size := by
      rw [Nat.add_mul, Nat.add_assoc, parts, Nat.mul_right_comm, Nat.mul_comm (e.high / under.natAbs), Exact.size,
        show (64 - 64 : Nat) = 0 from rfl, Nat.pow_zero, Nat.div_one]
      generalize under.natAbs * (e.high / under.natAbs) = a at *
      generalize e.high % under.natAbs = c at *
      omega
    rw [whole]

/-- `fparith_scaled`. -/
def scaled (x y : Int) (shift : Nat) (style : Style) (wraps : Bool) : Int :=
  exactShifted (exactProduct x y) shift style wraps

/-- `fparith_scaled` is the exact product over `2 ^ shift`, with one round. -/
theorem scaled_standard (x y : Int) (hx : Number x) (hy : Number y) (shift : Nat) (hs : shift ≤ 63) (style : Style)
    (wraps : Bool) : scaled x y shift style wraps = kept (roundBy style (x * y) shift) wraps := by
  obtain ⟨number, words, _⟩ := exactProduct_number x y hx hy
  unfold scaled
  rw [exactShifted_value _ words _ hs, number]

/-- The sum of two products, as `fparith_dot` makes it. -/
def dotExact (x y ox oy : Int) : Exact := exactSum (exactProduct x ox) (exactProduct y oy)

/-- The difference of two products, as `fparith_cross` makes it. -/
def crossExact (x y ox oy : Int) : Exact := exactSum (exactProduct x oy) (exactMinus (exactProduct y ox))

/-- The sum of two products of numbers of 64 bits is whole. -/
theorem dotExact_number (x y ox oy : Int) (hx : Number x) (hy : Number y) (hox : Number ox) (hoy : Number oy) :
    (dotExact x y ox oy).number = x * ox + y * oy ∧ (dotExact x y ox oy).Words ∧
      (dotExact x y ox oy).size ≤ x.natAbs * ox.natAbs + y.natAbs * oy.natAbs := by
  obtain ⟨n1, w1, s1⟩ := exactProduct_number x ox hx hox
  obtain ⟨n2, w2, s2⟩ := exactProduct_number y oy hy hoy
  obtain ⟨_, _⟩ := hx
  obtain ⟨_, _⟩ := hy
  obtain ⟨_, _⟩ := hox
  obtain ⟨_, _⟩ := hoy
  have b1 := product_size x ox 9223372036854775808 9223372036854775808 (by omega) (by omega)
  have b2 := product_size y oy 9223372036854775808 9223372036854775808 (by omega) (by omega)
  have whole := exactSum_number _ _ w1 w2 (by rw [s1, s2]; omega)
  rw [n1, n2, s1, s2] at whole
  exact whole

/-- The difference of two products of numbers of 64 bits is whole. -/
theorem crossExact_number (x y ox oy : Int) (hx : Number x) (hy : Number y) (hox : Number ox) (hoy : Number oy) :
    (crossExact x y ox oy).number = x * oy - y * ox ∧ (crossExact x y ox oy).Words := by
  obtain ⟨n1, w1, s1⟩ := exactProduct_number x oy hx hoy
  obtain ⟨n2, w2, s2⟩ := exactProduct_number y ox hy hox
  obtain ⟨_, _⟩ := hx
  obtain ⟨_, _⟩ := hy
  obtain ⟨_, _⟩ := hox
  obtain ⟨_, _⟩ := hoy
  have b1 := product_size x oy 9223372036854775808 9223372036854775808 (by omega) (by omega)
  have b2 := product_size y ox 9223372036854775808 9223372036854775808 (by omega) (by omega)
  have s3 : (exactMinus (exactProduct y ox)).size = y.natAbs * ox.natAbs := s2
  have whole := exactSum_number (exactProduct x oy) (exactMinus (exactProduct y ox)) w1 w2 (by rw [s1, s3]; omega)
  rw [n1, exactMinus_number, n2] at whole
  exact ⟨by rw [crossExact, whole.1, Int.sub_eq_add_neg], whole.2.1⟩

/-- `fparith_dot` is the exact sum of the two products, with one round. -/
theorem dot_standard (x y ox oy : Int) (hx : Number x) (hy : Number y) (hox : Number ox) (hoy : Number oy) (shift : Nat)
    (hs : shift ≤ 63) (style : Style) (wraps : Bool) :
    exactShifted (dotExact x y ox oy) shift style wraps = kept (roundBy style (x * ox + y * oy) shift) wraps := by
  obtain ⟨number, words, _⟩ := dotExact_number x y ox oy hx hy hox hoy
  rw [exactShifted_value _ words _ hs, number]

/-- `fparith_cross` is the exact difference of the two products, with one round. -/
theorem cross_standard (x y ox oy : Int) (hx : Number x) (hy : Number y) (hox : Number ox) (hoy : Number oy)
    (shift : Nat) (hs : shift ≤ 63) (style : Style) (wraps : Bool) :
    exactShifted (crossExact x y ox oy) shift style wraps = kept (roundBy style (x * oy - y * ox) shift) wraps := by
  obtain ⟨number, words⟩ := crossExact_number x y ox oy hx hy hox hoy
  rw [exactShifted_value _ words _ hs, number]

/-- A side inside `2 ^ 62`. -/
def Side (n : Int) : Prop := -4611686018427387904 ≤ n ∧ n ≤ 4611686018427387904

theorem Side.number {n : Int} (h : Side n) : Number n := by
  obtain ⟨_, _⟩ := h
  exact ⟨by omega, by omega⟩

/-- The sum of three products, as `fparith_dot_three` makes it. -/
def dotThreeExact (x y z ox oy oz : Int) : Exact := exactSum (dotExact x y ox oy) (exactProduct z oz)

/-- The sum of three products of sides inside `2 ^ 62` is whole. -/
theorem dotThreeExact_number (x y z ox oy oz : Int) (hx : Side x) (hy : Side y) (hz : Side z) (hox : Side ox)
    (hoy : Side oy) (hoz : Side oz) :
    (dotThreeExact x y z ox oy oz).number = x * ox + y * oy + z * oz ∧ (dotThreeExact x y z ox oy oz).Words := by
  obtain ⟨n1, w1, s1⟩ := dotExact_number x y ox oy hx.number hy.number hox.number hoy.number
  obtain ⟨n2, w2, s2⟩ := exactProduct_number z oz hz.number hoz.number
  obtain ⟨_, _⟩ := hx
  obtain ⟨_, _⟩ := hy
  obtain ⟨_, _⟩ := hz
  obtain ⟨_, _⟩ := hox
  obtain ⟨_, _⟩ := hoy
  obtain ⟨_, _⟩ := hoz
  have b1 := product_size x ox 4611686018427387904 4611686018427387904 (by omega) (by omega)
  have b2 := product_size y oy 4611686018427387904 4611686018427387904 (by omega) (by omega)
  have b3 := product_size z oz 4611686018427387904 4611686018427387904 (by omega) (by omega)
  have whole := exactSum_number _ _ w1 w2 (by rw [s2]; omega)
  rw [n1, n2] at whole
  exact ⟨whole.1, whole.2.1⟩

/-- `fparith_dot_three` is the exact sum of the three products, with one round. -/
theorem dotThree_standard (x y z ox oy oz : Int) (hx : Side x) (hy : Side y) (hz : Side z) (hox : Side ox)
    (hoy : Side oy) (hoz : Side oz) (shift : Nat) (hs : shift ≤ 63) (style : Style) (wraps : Bool) :
    exactShifted (dotThreeExact x y z ox oy oz) shift style wraps =
      kept (roundBy style (x * ox + y * oy + z * oz) shift) wraps := by
  obtain ⟨number, words⟩ := dotThreeExact_number x y z ox oy oz hx hy hz hox hoy hoz
  rw [exactShifted_value _ words _ hs, number]

/-- `fparith_ratio` is the exact product over a number, with one round. -/
theorem ratio_standard (x y under : Int) (hx : Number x) (hy : Number y) (hu : Number under) (some : under ≠ 0)
    (style : Style) (wraps : Bool) :
    exactDivided (exactProduct x y) under style wraps = kept (quotient style (x * y) under) wraps := by
  obtain ⟨number, words, _⟩ := exactProduct_number x y hx hy
  rw [exactDivided_value _ words _ hu some, number]

/-- `fparith_dot_over` is the exact sum of the two products over a number, with one round. -/
theorem dotOver_standard (x y ox oy under : Int) (hx : Number x) (hy : Number y) (hox : Number ox) (hoy : Number oy)
    (hu : Number under) (some : under ≠ 0) (style : Style) (wraps : Bool) :
    exactDivided (dotExact x y ox oy) under style wraps = kept (quotient style (x * ox + y * oy) under) wraps := by
  obtain ⟨number, words, _⟩ := dotExact_number x y ox oy hx hy hox hoy
  rw [exactDivided_value _ words _ hu some, number]

/-- `fparith_cross_over` is the exact difference of the two products over a number, with one round. -/
theorem crossOver_standard (x y ox oy under : Int) (hx : Number x) (hy : Number y) (hox : Number ox) (hoy : Number oy)
    (hu : Number under) (some : under ≠ 0) (style : Style) (wraps : Bool) :
    exactDivided (crossExact x y ox oy) under style wraps = kept (quotient style (x * oy - y * ox) under) wraps := by
  obtain ⟨number, words⟩ := crossExact_number x y ox oy hx hy hox hoy
  rw [exactDivided_value _ words _ hu some, number]

/-- The power of `fparith_inverse`. -/
def power (parts : Nat) : Exact :=
  ⟨if parts < 64 then 2 ^ parts else 0, if parts < 64 then 0 else 2 ^ (parts - 64), false⟩

/-- `fparith_inverse` is `2 ^ parts` over the number, with one round. -/
theorem inverse_standard (x : Int) (hx : Number x) (some : x ≠ 0) (parts : Nat) (hp : parts ≤ 126) (style : Style)
    (wraps : Bool) :
    exactDivided (power parts) x style wraps = kept (quotient style (2 ^ parts : Nat) x) wraps := by
  have words : (power parts).Words ∧ (power parts).size = 2 ^ parts := by
    unfold power Exact.Words Exact.size
    by_cases h : parts < 64
    · have b : 2 ^ parts ≤ 2 ^ 63 := Nat.pow_le_pow_right (by decide) (by omega)
      simp only [h, ↓reduceIte]
      omega
    · have b : 2 ^ (parts - 64) ≤ 2 ^ 63 := Nat.pow_le_pow_right (by decide) (by omega)
      have e : 2 ^ parts = 18446744073709551616 * 2 ^ (parts - 64) := by
        rw [show (18446744073709551616 : Nat) = 2 ^ 64 from rfl, ← Nat.pow_add, show 64 + (parts - 64) = parts by omega]
      simp only [h, ↓reduceIte]
      omega
  have number : (power parts).number = ((2 ^ parts : Nat) : Int) := by
    rw [Exact.number, words.2]; simp [power, signed]
  rw [exactDivided_value _ words.1 _ hx some, number]

/-- `fparith_exact_sign`. -/
def exactSign (e : Exact) : Int := if e.low ≠ 0 ∨ e.high ≠ 0 then (if e.isBelow then -1 else 1) else 0

/-- `fparith_products_order`. -/
def order (x by_ other otherBy : Int) : Int :=
  exactSign (exactSum (exactProduct x by_) (exactMinus (exactProduct other otherBy)))

/-- The order of two products is that of the exact products, for all numbers of 64 bits. -/
theorem order_standard (x by_ other otherBy : Int) (hx : Number x) (hb : Number by_) (ho : Number other)
    (hob : Number otherBy) :
    order x by_ other otherBy =
      if x * by_ < other * otherBy then -1 else if x * by_ = other * otherBy then 0 else 1 := by
  obtain ⟨number, words⟩ := crossExact_number x other otherBy by_ hx ho hob hb
  have sign : ∀ e : Exact, exactSign e = if e.number < 0 then -1 else if e.number = 0 then 0 else 1 := by
    intro e
    unfold exactSign Exact.number Exact.size signed
    cases e.isBelow <;> simp only [Bool.false_eq_true, ↓reduceIte] <;> (repeat' split) <;> omega
  unfold order
  rw [crossExact] at number
  rw [sign, number]
  (repeat' split) <;> omega

/-- `fparith_unwound`. The division of C rounds toward 0. -/
def unwound (angle before round : Int) : Int :=
  let past := before - angle + round.tdiv 2
  let rounds := (past - if past < 0 then round - 1 else 0).tdiv round
  angle + rounds * round

/-- The turn goes by whole rounds to the one in the round about `before`. -/
theorem unwound_standard (angle before round : Int) (pos : 0 < round) :
    (∃ rounds : Int, unwound angle before round = angle + rounds * round) ∧
      2 * (unwound angle before round - before) ≤ round ∧ -round - 1 ≤ 2 * (unwound angle before round - before) := by
  refine ⟨⟨_, rfl⟩, ?_⟩
  have half : round.tdiv 2 = round / 2 := Int.tdiv_eq_ediv_of_nonneg (by omega)
  have floor : ∀ past : Int, (past - if past < 0 then round - 1 else 0).tdiv round = past / round := by
    intro past
    by_cases h : past < 0
    · simp only [h, ↓reduceIte]
      have e : past - (round - 1) = -(-past + round - 1) := by omega
      rw [e, Int.neg_tdiv, Int.tdiv_eq_ediv_of_nonneg (by omega)]
      have p1 := Int.mul_ediv_add_emod (-past + round - 1) round
      have l1 := Int.emod_nonneg (-past + round - 1) (Int.ne_of_gt pos)
      have h1 := Int.emod_lt_of_pos (-past + round - 1) pos
      have u := (Int.ediv_emod_unique (a := past) (b := round) (r := round - 1 - (-past + round - 1) % round)
        (q := -((-past + round - 1) / round)) pos).mpr ⟨by rw [Int.mul_neg]; omega, by omega, by omega⟩
      exact u.1.symm
    · simp only [h, ↓reduceIte, Int.sub_zero]
      exact Int.tdiv_eq_ediv_of_nonneg (by omega)
  unfold unwound
  simp only
  rw [floor, half]
  have p := Int.mul_ediv_add_emod (before - angle + round / 2) round
  have l := Int.emod_nonneg (before - angle + round / 2) (Int.ne_of_gt pos)
  have h := Int.emod_lt_of_pos (before - angle + round / 2) pos
  rw [Int.mul_comm] at p
  generalize (before - angle + round / 2) / round * round = m at *
  omega

end Fparith
