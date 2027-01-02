import Fparith.Held

/-!
# fparith, the operations

Each theorem holds for every two numbers of 64 bits with a sign, every three forms of 2 to 64 bits, and each of the four
styles. The right side is the rule of IEEE Std 1076, `fixed_generic_pkg`: the exact result, and one `resize` to the form
that the caller asks for.

- `fresized_standard`. `fparith_resized`.
- `fproduct_standard`. `fparith_product`.
- `fsum_standard`, `fdifference_standard`. `fparith_sum` and `fparith_difference`, at the finer point of the two forms.
- `divided_state`, `fquotient_standard`. `fparith_quotient`. It cuts the quotient toward 0 at 3 bits below its own form,
  and then rounds to that form.
- `product_nearest`. A product inside its form is within a half of the last bit of the exact product.
- `fnarrowProduct_standard`. `fparith_narrow_product`, for numbers of 32 bits, gives the same number.
-/

namespace Fparith

/-- A number of 64 bits with a sign. -/
def Number (n : Int) : Prop := -9223372036854775808 ≤ n ∧ n ≤ 9223372036854775807

/-- `wide_of`. The word of a number below 0, taken from 0, is its magnitude. -/
def wideOf (n : Int) : Wide := ⟨n.natAbs, 0, 0⟩

theorem wideOf_value (n : Int) (h : Number n) :
    (wideOf n).value = n.natAbs ∧ (wideOf n).Words ∧ n.natAbs ≤ 9223372036854775808 := by
  obtain ⟨low, high⟩ := h
  simp only [wideOf, Wide.value, Wide.Words]
  omega

/-- The sign and the magnitude of a number make the number. -/
theorem signed_natAbs (n : Int) : signed (decide (n < 0)) n.natAbs = n := by
  unfold signed
  by_cases h : n < 0
  · simp only [h, decide_true, ↓reduceIte]; omega
  · simp only [h, decide_false, Bool.false_eq_true, ↓reduceIte]; omega

/-- The bits below the point of a form are 63 at most. -/
theorem Form.Right.part_le {f : Form} (h : f.Right) : f.part ≤ 63 := by
  obtain ⟨_, _, _⟩ := h
  omega

/-- A power of 2 up to `2 ^ 63`. -/
theorem power_le (k : Nat) (h : k ≤ 63) : 2 ^ k ≤ 9223372036854775808 :=
  Nat.pow_le_pow_right (by decide) h

/-- `fparith_resized`. -/
def fresized (n : Int) (fromForm to : Form) (style : Style) (wraps : Bool) : Int :=
  resized (wideOf n) (decide (n < 0)) fromForm.part to style wraps

/-- `fparith_resized` gives the `resize` of the standard. -/
theorem fresized_standard (n : Int) (h : Number n) (fromForm to : Form) (ht : to.Right) (style : Style) (wraps : Bool) :
    fresized n fromForm to style wraps = resize n fromForm.part to style wraps := by
  obtain ⟨value, words, small⟩ := wideOf_value n h
  have up := power_le (to.part - fromForm.part) (by have := ht.part_le; omega)
  have room : 2 ^ (to.part - fromForm.part) * (wideOf n).value ≤ 9223372036854775808 * 9223372036854775808 := by
    rw [value]; exact Nat.mul_le_mul up small
  unfold fresized
  rw [resized_value _ words _ _ _ ht _ _ (by omega), value, signed_natAbs]

/-- `fparith_product`. -/
def fproduct (x y : Int) (fx fy to : Form) (style : Style) (wraps : Bool) : Int :=
  resized (product (wideOf x).a (wideOf y).a) (decide (x < 0) != decide (y < 0)) (fx.part + fy.part) to style wraps

/-- The sign of a product is below 0 where the signs of its factors differ. -/
theorem signed_product (x y : Int) :
    signed (decide (x < 0) != decide (y < 0)) (x.natAbs * y.natAbs) = x * y := by
  unfold signed
  by_cases hx : x < 0 <;> by_cases hy : y < 0 <;>
    simp only [hx, hy, decide_true, decide_false, bne_self_eq_false, Bool.false_bne, Bool.true_bne, Bool.not_false,
      Bool.false_eq_true, ↓reduceIte, Int.natCast_mul]
  · rw [show (x.natAbs : Int) = -x by omega, show (y.natAbs : Int) = -y by omega, Int.neg_mul_neg]
  · rw [show (x.natAbs : Int) = -x by omega, show (y.natAbs : Int) = y by omega, Int.neg_mul, Int.neg_neg]
  · rw [show (x.natAbs : Int) = x by omega, show (y.natAbs : Int) = -y by omega, Int.mul_neg, Int.neg_neg]
  · rw [show (x.natAbs : Int) = x by omega, show (y.natAbs : Int) = y by omega]

/-- `fparith_product` gives the exact product, resized by the standard. -/
theorem fproduct_standard (x y : Int) (hx : Number x) (hy : Number y) (fx fy to : Form) (ht : to.Right)
    (style : Style) (wraps : Bool) :
    fproduct x y fx fy to style wraps = resize (x * y) (fx.part + fy.part) to style wraps := by
  obtain ⟨_, _, sx⟩ := wideOf_value x hx
  obtain ⟨_, _, sy⟩ := wideOf_value y hy
  have whole := product_value x.natAbs y.natAbs (by omega) (by omega)
  have up := power_le (to.part - (fx.part + fy.part)) (by have := ht.part_le; omega)
  have small : x.natAbs * y.natAbs ≤ 9223372036854775808 * 9223372036854775808 := Nat.mul_le_mul sx sy
  have room : 2 ^ (to.part - (fx.part + fy.part)) * (x.natAbs * y.natAbs) ≤
      9223372036854775808 * (9223372036854775808 * 9223372036854775808) := Nat.mul_le_mul up small
  unfold fproduct
  simp only [wideOf]
  rw [resized_value _ whole.2 _ _ _ ht _ _ (by rw [whole.1]; omega), whole.1, signed_product]

/-- `fparith_signed_sum`. -/
def fsignedSum (x : Int) (xBelow : Bool) (y : Int) (yBelow : Bool) (fx fy to : Form) (style : Style) (wraps : Bool) : Int :=
  let part := if fx.part > fy.part then fx.part else fy.part
  let first := raised (wideOf x) (part - fx.part)
  let second := raised (wideOf y) (part - fy.part)
  if xBelow = yBelow then resized (sum first second) xBelow part to style wraps
  else if below first second then resized (less second first) yBelow part to style wraps
  else resized (less first second) xBelow part to style wraps

/-- The sum of two magnitudes with their signs, each at the finer point, resized by the standard. -/
theorem fsignedSum_value (x : Int) (xBelow : Bool) (y : Int) (yBelow : Bool) (hx : Number x) (hy : Number y)
    (fx fy to : Form) (hfx : fx.Right) (hfy : fy.Right) (ht : to.Right) (style : Style) (wraps : Bool) :
    fsignedSum x xBelow y yBelow fx fy to style wraps =
      resize (signed xBelow x.natAbs * (2 ^ ((if fx.part > fy.part then fx.part else fy.part) - fx.part) : Nat) +
        signed yBelow y.natAbs * (2 ^ ((if fx.part > fy.part then fx.part else fy.part) - fy.part) : Nat))
        (if fx.part > fy.part then fx.part else fy.part) to style wraps := by
  obtain ⟨vx, wx, sx⟩ := wideOf_value x hx
  obtain ⟨vy, wy, sy⟩ := wideOf_value y hy
  have px := hfx.part_le
  have py := hfy.part_le
  have pt := ht.part_le
  unfold fsignedSum
  simp only
  generalize hp : (if fx.part > fy.part then fx.part else fy.part) = part
  have limit : part ≤ 63 := by rw [← hp]; split <;> omega
  have rx : 2 ^ (part - fx.part) * (wideOf x).value ≤ 9223372036854775808 * 9223372036854775808 := by
    rw [vx]; exact Nat.mul_le_mul (power_le _ (by omega)) sx
  have ry : 2 ^ (part - fy.part) * (wideOf y).value ≤ 9223372036854775808 * 9223372036854775808 := by
    rw [vy]; exact Nat.mul_le_mul (power_le _ (by omega)) sy
  obtain ⟨ux, uxw⟩ := raised_value (wideOf x) wx (part - fx.part) (by omega)
  obtain ⟨uy, uyw⟩ := raised_value (wideOf y) wy (part - fy.part) (by omega)
  rw [vx] at ux rx
  rw [vy] at uy ry
  rw [← signed_mul, ← signed_mul]
  rw [← ux] at rx ⊢
  rw [← uy] at ry ⊢
  generalize raised (wideOf x) (part - fx.part) = a at *
  generalize raised (wideOf y) (part - fy.part) = b at *
  have up := power_le (to.part - part) (by omega)
  have fits : ∀ m : Nat, m ≤ 2 * (9223372036854775808 * 9223372036854775808) →
      2 ^ (to.part - part) * m < 3138550867693340381917894711603833208051177722232017256448 := by
    intro m hm
    have h := Nat.mul_le_mul up hm
    omega
  by_cases same : xBelow = yBelow
  · rw [ite_eq_left same]
    have whole := sum_value a b uxw uyw (room_of _ uxw (by omega)) (by
      have := uyw; simp only [Wide.value, Wide.Words] at *; omega)
    rw [resized_value _ whole.2 _ _ _ ht _ _ (fits _ (by rw [whole.1]; omega)), whole.1, same]
    congr 1
    cases yBelow <;> simp only [signed, Bool.false_eq_true, ↓reduceIte] <;> omega
  · rw [ite_eq_right same]
    have order := below_value a b uxw uyw
    by_cases turned : below a b = true
    · rw [ite_eq_left turned]
      have smaller := order.mp turned
      have whole := less_value b a uyw uxw (by omega)
      rw [resized_value _ whole.2 _ _ _ ht _ _ (fits _ (by rw [whole.1]; omega)), whole.1]
      congr 1
      cases xBelow <;> cases yBelow <;> simp only [signed, Bool.false_eq_true, ↓reduceIte] <;> first
        | exact absurd rfl same
        | omega
    · rw [ite_eq_right turned]
      have larger : b.value ≤ a.value := by
        rcases Nat.lt_or_ge a.value b.value with h | h
        · exact absurd (order.mpr h) turned
        · exact h
      have whole := less_value a b uxw uyw larger
      rw [resized_value _ whole.2 _ _ _ ht _ _ (fits _ (by rw [whole.1]; omega)), whole.1]
      congr 1
      cases xBelow <;> cases yBelow <;> simp only [signed, Bool.false_eq_true, ↓reduceIte] <;> first
        | exact absurd rfl same
        | omega

/-- `fparith_sum`. -/
def fsum (x y : Int) (fx fy to : Form) (style : Style) (wraps : Bool) : Int :=
  fsignedSum x (decide (x < 0)) y (decide (y < 0)) fx fy to style wraps

/-- `fparith_difference`. -/
def fdifference (x y : Int) (fx fy to : Form) (style : Style) (wraps : Bool) : Int :=
  fsignedSum x (decide (x < 0)) y (decide (y ≥ 0)) fx fy to style wraps

/-- `fparith_sum` gives the exact sum at the finer point, resized by the standard. -/
theorem fsum_standard (x y : Int) (hx : Number x) (hy : Number y) (fx fy to : Form) (hfx : fx.Right)
    (hfy : fy.Right) (ht : to.Right) (style : Style) (wraps : Bool) :
    fsum x y fx fy to style wraps =
      resize (x * (2 ^ ((if fx.part > fy.part then fx.part else fy.part) - fx.part) : Nat) +
        y * (2 ^ ((if fx.part > fy.part then fx.part else fy.part) - fy.part) : Nat))
        (if fx.part > fy.part then fx.part else fy.part) to style wraps := by
  unfold fsum
  rw [fsignedSum_value x _ y _ hx hy fx fy to hfx hfy ht, signed_natAbs, signed_natAbs]

/-- `fparith_difference` gives the exact difference at the finer point, resized by the standard. -/
theorem fdifference_standard (x y : Int) (hx : Number x) (hy : Number y) (fx fy to : Form) (hfx : fx.Right)
    (hfy : fy.Right) (ht : to.Right) (style : Style) (wraps : Bool) :
    fdifference x y fx fy to style wraps =
      resize (x * (2 ^ ((if fx.part > fy.part then fx.part else fy.part) - fx.part) : Nat) -
        y * (2 ^ ((if fx.part > fy.part then fx.part else fy.part) - fy.part) : Nat))
        (if fx.part > fy.part then fx.part else fy.part) to style wraps := by
  have turned : signed (decide (y ≥ 0)) y.natAbs = -y := by
    unfold signed
    by_cases h : y ≥ 0
    · simp only [h, decide_true, ↓reduceIte]; omega
    · simp only [h, decide_false, Bool.false_eq_true, ↓reduceIte]; omega
  unfold fdifference
  rw [fsignedSum_value x _ y _ hx hy fx fy to hfx hfy ht, signed_natAbs, turned, Int.neg_mul, Int.sub_eq_add_neg]

/-- The state of the loop of `fparith_quotient`: the quotient and the rest. -/
structure Divided where
  quotient : Wide
  left : Nat

/-- The loop of `fparith_quotient` after `k` bits. -/
def divided (over under : Nat) : Nat → Divided
  | 0 => ⟨⟨over / under, 0, 0⟩, over % under⟩
  | k + 1 =>
    let s := divided over under k
    let left := word (s.left * 2)
    let fits := if left ≥ under then 1 else 0
    ⟨grown s.quotient fits, if fits ≠ 0 then left - under else left⟩

/-- After `k` bits the quotient and the rest are those of `over * 2 ^ k`. -/
theorem divided_state (over under : Nat) (ho : over ≤ 9223372036854775808) (pos : 0 < under)
    (hu : under ≤ 9223372036854775808) : ∀ k : Nat, k ≤ 66 →
    (divided over under k).quotient.value * under + (divided over under k).left = over * 2 ^ k ∧
      (divided over under k).left < under ∧ (divided over under k).quotient.Words
  | 0, _ => by
    have parts := Nat.div_add_mod over under
    have rest := Nat.mod_lt over pos
    have small := Nat.div_le_self over under
    simp only [divided, Wide.value, Wide.Words, Nat.pow_zero, Nat.mul_one, Nat.mul_zero, Nat.add_zero]
    refine ⟨by rw [Nat.mul_comm]; exact parts, rest, by omega⟩
  | k + 1, h => by
    obtain ⟨parts, rest, words⟩ := divided_state over under ho pos hu k (by omega)
    have power : 2 ^ k ≤ 2 ^ 66 := Nat.pow_le_pow_right (by decide) (by omega)
    have large : over * 2 ^ k ≤ 9223372036854775808 * 2 ^ 66 := Nat.mul_le_mul ho power
    have below : (divided over under k).quotient.value ≤ (divided over under k).quotient.value * under :=
      Nat.le_mul_of_pos_right _ pos
    have small : (divided over under k).quotient.value <
        3138550867693340381917894711603833208051177722232017256448 := by omega
    have room := room_of _ words small
    have next : over * 2 ^ (k + 1) = 2 * (over * 2 ^ k) := by
      rw [Nat.pow_succ, ← Nat.mul_assoc, Nat.mul_comm]
    have doubled : word ((divided over under k).left * 2) = (divided over under k).left * 2 := by
      simp only [word]; omega
    simp only [divided]
    rw [doubled, next, ← parts]
    by_cases fits : (divided over under k).left * 2 ≥ under
    · have step := grown_value (divided over under k).quotient 1 words (by omega) room
      simp only [fits, ↓reduceIte, ne_eq, Nat.one_ne_zero, not_false_eq_true]
      refine ⟨?_, by omega, step.2⟩
      rw [step.1, Nat.add_mul, Nat.one_mul, Nat.mul_assoc]
      omega
    · have step := grown_value (divided over under k).quotient 0 words (by omega) room
      simp only [fits, ↓reduceIte, ne_eq, not_true_eq_false]
      refine ⟨?_, by omega, step.2⟩
      rw [step.1, Nat.add_zero, Nat.mul_assoc]
      omega

/-- The quotient of the loop is the whole quotient of `over * 2 ^ k`. -/
theorem divided_value (over under : Nat) (ho : over ≤ 9223372036854775808) (pos : 0 < under)
    (hu : under ≤ 9223372036854775808) (k : Nat) (h : k ≤ 66) :
    (divided over under k).quotient.value = over * 2 ^ k / under := by
  obtain ⟨parts, rest, _⟩ := divided_state over under ho pos hu k h
  rw [← parts, Nat.mul_comm, Nat.mul_add_div pos, Nat.div_eq_of_lt rest, Nat.add_zero]

/-- The magnitude of `k` bits that are all 1. -/
def ones : Nat → Wide
  | 0 => ⟨0, 0, 0⟩
  | k + 1 => grown (ones k) 1

theorem ones_value : ∀ k : Nat, k ≤ 127 → (ones k).value + 1 = 2 ^ k ∧ (ones k).Words
  | 0, _ => by simp [ones, Wide.value, Wide.Words]
  | k + 1, h => by
    obtain ⟨value, words⟩ := ones_value k (by omega)
    have power : 2 ^ k ≤ 2 ^ 127 := Nat.pow_le_pow_right (by decide) (by omega)
    have step := grown_value (ones k) 1 words (by omega) (room_of _ words (by omega))
    refine ⟨?_, step.2⟩
    simp only [ones]
    rw [step.1, Nat.pow_succ]
    omega

/-- `fparith_quotient`. -/
def fquotient (x y : Int) (fx fy to : Form) (style : Style) (wraps : Bool) : Int :=
  let part := fx.part + fy.whole - 1
  let own := fx.whole + fx.part + fy.whole + fy.part
  let bits := fy.whole + fy.part + 3 - 1
  if y = 0 then resized (ones (own - 1)) false part to style wraps
  else
    let isBelow := decide (x < 0) != decide (y < 0)
    resized (rounded (divided (wideOf x).a (wideOf y).a bits).quotient 3 isBelow style) isBelow part to style wraps

/-- The division of the standard. A quotient by 0 is the greatest number of the quotient's own form. Else the standard
cuts the quotient toward 0 at 3 bits below that form, `fixed_guard_bits`, rounds it to the form, and resizes it. -/
def divide (x y : Int) (fx fy to : Form) (style : Style) (wraps : Bool) : Int :=
  let part := fx.part + fy.whole - 1
  let cut := (x * (2 ^ (fy.whole + fy.part + 2) : Nat)).tdiv y
  if y = 0 then resize ((2 ^ (fx.whole + fx.part + fy.whole + fy.part - 1) : Nat) - 1) part to style wraps
  else resize (roundBy style cut 3) part to style wraps

/-- A rounded magnitude is one above its quotient at most. -/
theorem rounded_bound (w : Wide) (hw : w.Words) (down : Nat) (isBelow : Bool) (style : Style)
    (room : w.value < 3138550867693340381917894711603833208051177722232017256448) :
    (rounded w down isBelow style).value ≤ w.value / 2 ^ down + 1 := by
  obtain ⟨value, words, _⟩ := shifted_state w hw down
  have less : w.value / 2 ^ down ≤ w.value := Nat.div_le_self _ _
  have fits := room_of (shifted w down).wide words (by omega)
  cases style with
  | nearest =>
    simp only [rounded]
    rw [(next_value (shifted w down).wide _ words (by split <;> omega) fits).1, value]
    split <;> omega
  | down =>
    simp only [rounded]
    rw [(next_value (shifted w down).wide _ words (by split <;> omega) fits).1, value]
    split <;> omega
  | zero =>
    simp only [rounded]
    rw [(next_value (shifted w down).wide 0 words (by omega) fits).1, value]
    omega
  | up =>
    simp only [rounded]
    rw [(next_value (shifted w down).wide _ words (by split <;> omega) fits).1, value]
    split <;> omega
  | halfUp =>
    simp only [rounded]
    rw [(next_value (shifted w down).wide _ words (by split <;> omega) fits).1, value]
    split <;> omega

/-- The quotient of the magnitudes, with the sign of the quotient, is the quotient cut toward 0. -/
theorem signed_quotient (x y : Int) (k : Nat) :
    signed (decide (x < 0) != decide (y < 0)) (x.natAbs * 2 ^ k / y.natAbs) = (x * (2 ^ k : Nat)).tdiv y := by
  unfold signed
  have cast : ∀ a b : Nat, ((a / b : Nat) : Int) = (a : Int).tdiv b := fun a b => rfl
  by_cases hx : x < 0 <;> by_cases hy : y < 0 <;>
    simp only [hx, hy, decide_true, decide_false, bne_self_eq_false, Bool.false_bne, Bool.true_bne, Bool.not_false,
      Bool.false_eq_true, ↓reduceIte] <;> rw [cast, Int.natCast_mul]
  · rw [show (x.natAbs : Int) = -x by omega, show (y.natAbs : Int) = -y by omega, Int.neg_mul, Int.neg_tdiv,
      Int.tdiv_neg, Int.neg_neg]
  · rw [show (x.natAbs : Int) = -x by omega, show (y.natAbs : Int) = y by omega, Int.neg_mul, Int.neg_tdiv, Int.neg_neg]
  · rw [show (x.natAbs : Int) = x by omega, show (y.natAbs : Int) = -y by omega, Int.tdiv_neg, Int.neg_neg]
  · rw [show (x.natAbs : Int) = x by omega, show (y.natAbs : Int) = y by omega]

/-- `fparith_quotient` gives the division of the standard. -/
theorem fquotient_standard (x y : Int) (hx : Number x) (hy : Number y) (fx fy to : Form) (hfx : fx.Right)
    (hfy : fy.Right) (ht : to.Right) (style : Style) (wraps : Bool) :
    fquotient x y fx fy to style wraps = divide x y fx fy to style wraps := by
  obtain ⟨_, _, sx⟩ := wideOf_value x hx
  obtain ⟨_, _, sy⟩ := wideOf_value y hy
  have pt := ht.part_le
  obtain ⟨_, _, bx⟩ := hfx
  obtain ⟨_, _, byy⟩ := hfy
  have up := power_le (to.part - (fx.part + fy.whole - 1)) (by omega)
  unfold fquotient divide
  simp only
  by_cases zero : y = 0
  · rw [ite_eq_left zero, ite_eq_left zero]
    obtain ⟨value, words⟩ := ones_value (fx.whole + fx.part + fy.whole + fy.part - 1) (by omega)
    have power : 2 ^ (fx.whole + fx.part + fy.whole + fy.part - 1) ≤ 2 ^ 127 :=
      Nat.pow_le_pow_right (by decide) (by omega)
    have small : (ones (fx.whole + fx.part + fy.whole + fy.part - 1)).value ≤ 2 ^ 127 := by omega
    have room := Nat.mul_le_mul up small
    rw [resized_value _ words _ _ _ ht _ _ (by omega)]
    congr 1
    simp only [signed, Bool.false_eq_true, ↓reduceIte]
    omega
  · rw [ite_eq_right zero, ite_eq_right zero]
    have bits : fy.whole + fy.part + 3 - 1 = fy.whole + fy.part + 2 := by omega
    have some : 0 < y.natAbs := by omega
    simp only [wideOf]
    rw [bits]
    have value := divided_value x.natAbs y.natAbs sx some sy (fy.whole + fy.part + 2) (by omega)
    obtain ⟨_, _, words⟩ := divided_state x.natAbs y.natAbs sx some sy (fy.whole + fy.part + 2) (by omega)
    have power : 2 ^ (fy.whole + fy.part + 2) ≤ 2 ^ 66 := Nat.pow_le_pow_right (by decide) (by omega)
    have large := Nat.mul_le_mul sx power
    have smaller : x.natAbs * 2 ^ (fy.whole + fy.part + 2) / y.natAbs ≤ x.natAbs * 2 ^ (fy.whole + fy.part + 2) :=
      Nat.div_le_self _ _
    have room : (divided x.natAbs y.natAbs (fy.whole + fy.part + 2)).quotient.value <
        3138550867693340381917894711603833208051177722232017256448 := by rw [value]; omega
    have bound := rounded_bound _ words 3 (decide (x < 0) != decide (y < 0)) style room
    have bound2 : (rounded (divided x.natAbs y.natAbs (fy.whole + fy.part + 2)).quotient 3
        (decide (x < 0) != decide (y < 0)) style).value ≤ 2 ^ 126 + 1 := by omega
    have fits := Nat.mul_le_mul up bound2
    obtain ⟨v, w⟩ := rounded_by _ words 3 (decide (x < 0) != decide (y < 0)) style room
    rw [resized_value _ w _ _ _ ht _ _ (by omega), v, value, signed_quotient]

/-- A product that its form has room for lies within a half of the last bit of the exact product. -/
theorem product_nearest (x y : Int) (hx : Number x) (hy : Number y) (fx fy to : Form) (ht : to.Right)
    (finer : to.part ≤ fx.part + fy.part)
    (low : -(2 ^ (to.whole + to.part - 1) : Nat) ≤ roundEven (x * y) (fx.part + fy.part - to.part))
    (high : roundEven (x * y) (fx.part + fy.part - to.part) ≤ (2 ^ (to.whole + to.part - 1) : Nat) - 1) :
    2 * ((2 ^ (fx.part + fy.part - to.part) : Nat) * fproduct x y fx fy to .nearest false - x * y) ≤
        (2 ^ (fx.part + fy.part - to.part) : Nat) ∧
      2 * (x * y - (2 ^ (fx.part + fy.part - to.part) : Nat) * fproduct x y fx fy to .nearest false) ≤
        (2 ^ (fx.part + fy.part - to.part) : Nat) := by
  have up : to.part - (fx.part + fy.part) = 0 := by omega
  have same : fproduct x y fx fy to .nearest false = roundEven (x * y) (fx.part + fy.part - to.part) := by
    rw [fproduct_standard x y hx hy fx fy to ht]
    unfold resize
    simp only [up, Nat.pow_zero, Int.natCast_one, Int.mul_one, Bool.false_eq_true, ↓reduceIte]
    exact saturated_same _ _ low high
  rw [same]
  exact roundEven_near (x * y) (fx.part + fy.part - to.part)

/-- `fparith_narrow_product`. The shift of a number with a sign rounds down, as the assert of `fparith.c` asks. -/
def fnarrowProduct (x y : Int) (shift : Nat) (to : Form) : Int :=
  let exact := x * y
  let step : Int := (2 ^ shift : Nat)
  let down := exact / step
  let left := exact - down * step
  let apart := step - left
  let rounded := down + if left > apart ∨ (left = apart ∧ down % 2 = 1) then 1 else 0
  let most : Int := (2 ^ (to.whole + to.part - 1) : Nat) - 1
  if rounded > most then most else if rounded < -most - 1 then -most - 1 else rounded

/-- `fparith_narrow_product` gives the product of the standard. -/
theorem fnarrowProduct_standard (x y : Int) (hx : Number x) (hy : Number y) (fx fy to : Form) (ht : to.Right)
    (finer : to.part ≤ fx.part + fy.part) :
    fnarrowProduct x y (fx.part + fy.part - to.part) to = fproduct x y fx fy to .nearest false := by
  have up : to.part - (fx.part + fy.part) = 0 := by omega
  rw [fproduct_standard x y hx hy fx fy to ht]
  unfold fnarrowProduct resize roundBy quotientBy saturated
  simp only [up, Nat.pow_zero, Int.natCast_one, Int.mul_one, Bool.false_eq_true, ↓reduceIte]
  have parts := Int.mul_ediv_add_emod (x * y) ((2 ^ (fx.part + fy.part - to.part) : Nat) : Int)
  rw [Int.mul_comm] at parts
  have rest : x * y - x * y / ((2 ^ (fx.part + fy.part - to.part) : Nat) : Int) *
      ((2 ^ (fx.part + fy.part - to.part) : Nat) : Int) =
      x * y % ((2 ^ (fx.part + fy.part - to.part) : Nat) : Int) := by omega
  rw [rest]
  generalize x * y / ((2 ^ (fx.part + fy.part - to.part) : Nat) : Int) = q
  generalize x * y % ((2 ^ (fx.part + fy.part - to.part) : Nat) : Int) = r
  generalize ((2 ^ (fx.part + fy.part - to.part) : Nat) : Int) = p
  generalize ((2 ^ (to.whole + to.part - 1) : Nat) : Int) = m
  have least : -(m - 1) - 1 = -m := by omega
  rw [least]
  by_cases h : 2 * r > p ∨ 2 * r = p ∧ q % 2 = 1
  · rw [ite_eq_left h, ite_eq_left (show r > p - r ∨ r = p - r ∧ q % 2 = 1 by omega)]
  · rw [ite_eq_right h, ite_eq_right (show ¬(r > p - r ∨ r = p - r ∧ q % 2 = 1) by omega), Int.add_zero]

/-- The numbers of the C stay inside 64 bits. Two numbers of 32 bits have a product of 63 bits, and the shift is 62 at
most. -/
theorem narrow_range (x y : Int) (hx : -2147483648 ≤ x ∧ x ≤ 2147483647) (hy : -2147483648 ≤ y ∧ y ≤ 2147483647) :
    -4611686018427387904 ≤ x * y ∧ x * y ≤ 4611686018427387904 := by
  have h := Int.natAbs_mul x y
  have bound : x.natAbs * y.natAbs ≤ 2147483648 * 2147483648 := Nat.mul_le_mul (by omega) (by omega)
  omega

end Fparith
