import Fparith.Round

/-!
# fparith, a result in its form

- `held`, `held_saturated`, `held_wrapped`. `wide_held` gives the saturated number, or the wrapped one.
- `Form`, `resize`. A form, and the `resize` of the standard on an exact number.
- `resized`, `resized_value`. `wide_resized` gives the `resize` of the standard, for each of the four styles.
-/

namespace Fparith

/-- The number with a sign that the bits of a word are, as the last line of `wide_held` reads them. -/
def toSigned (bits : Nat) : Int := if bits ≤ 9223372036854775807 then bits else -((18446744073709551615 - bits : Nat) : Int) - 1

/-- `wide_held`, where the form has `top + 1` bits. The mask of the form is the rest by `2 ^ (top + 1)`. Its or with the
bits past the form is their sum, as no bit is in both. -/
def held (w : Wide) (isBelow : Bool) (top : Nat) (wraps : Bool) : Int :=
  let least := 2 ^ top
  let most := if isBelow then least else least - 1
  let past : Prop := w.b ≠ 0 ∨ w.c ≠ 0 ∨ w.a > most
  let low := (if isBelow then wordLess 0 w.a else w.a) % (2 * least)
  let wrappedBits := if low ≥ least then low + (18446744073709551616 - 2 * least) else low
  let saturatedBits := if isBelow then wordLess 0 most else most
  toSigned (if past ∧ wraps = false then saturatedBits else wrappedBits)

/-- The word has a whole count of the numbers of a form of 64 bits at most. -/
theorem form_divides (top : Nat) (h : top ≤ 63) : ∃ k, 18446744073709551616 = 2 * 2 ^ top * k ∧ 0 < k := by
  refine ⟨2 ^ (63 - top), ?_, Nat.two_pow_pos _⟩
  rw [Nat.mul_assoc, ← Nat.pow_add, show top + (63 - top) = 63 by omega]

/-- The low bits of the word of a number are the low bits of the number. -/
theorem low_bits (w : Wide) (hw : w.Words) (isBelow : Bool) (top : Nat) (h : top ≤ 63) :
    (((if isBelow then wordLess 0 w.a else w.a) % (2 * 2 ^ top) : Nat) : Int) =
      signed isBelow w.value % ((2 * 2 ^ top : Nat) : Int) := by
  obtain ⟨k, whole, _⟩ := form_divides top h
  obtain ⟨ha, _, _⟩ := hw
  have wide : w.value = w.a + 18446744073709551616 * (w.b + 18446744073709551616 * w.c) := by
    simp only [Wide.value]; omega
  have folds : ∀ x j : Int, (x + ((2 * 2 ^ top : Nat) : Int) * j) % ((2 * 2 ^ top : Nat) : Int) =
      x % ((2 * 2 ^ top : Nat) : Int) := fun x j => Int.add_mul_emod_self_left x _ j
  have cast : (18446744073709551616 : Int) = ((2 * 2 ^ top : Nat) : Int) * (k : Int) := by
    rw [← Int.natCast_mul, ← whole]; rfl
  cases isBelow with
  | false =>
    simp only [Bool.false_eq_true, ↓reduceIte, signed]
    rw [wide, Int.natCast_emod]
    have e : ((w.a + 18446744073709551616 * (w.b + 18446744073709551616 * w.c) : Nat) : Int) =
        (w.a : Int) + ((2 * 2 ^ top : Nat) : Int) * ((k : Int) * ((w.b + 18446744073709551616 * w.c : Nat) : Int)) := by
      rw [← Int.mul_assoc, ← cast]; omega
    rw [e, folds]
  | true =>
    simp only [↓reduceIte, signed]
    rw [wide, Int.natCast_emod]
    by_cases zero : w.a = 0
    · have e0 : wordLess 0 w.a = 0 := by simp only [wordLess, word, zero]
      have e : (-((w.a + 18446744073709551616 * (w.b + 18446744073709551616 * w.c) : Nat) : Int)) =
          ((0 : Nat) : Int) + ((2 * 2 ^ top : Nat) : Int) *
            (-((k : Int) * ((w.b + 18446744073709551616 * w.c : Nat) : Int))) := by
        rw [Int.mul_neg, ← Int.mul_assoc, ← cast, zero]; omega
      rw [e0, e, folds]
    · have e0 : ((wordLess 0 w.a : Nat) : Int) = 18446744073709551616 - w.a := by
        simp only [wordLess, word]; omega
      have e : (-((w.a + 18446744073709551616 * (w.b + 18446744073709551616 * w.c) : Nat) : Int)) =
          ((wordLess 0 w.a : Nat) : Int) + ((2 * 2 ^ top : Nat) : Int) *
            (-((k : Int) * ((w.b + 18446744073709551616 * w.c + 1 : Nat) : Int))) := by
        rw [Int.mul_neg, ← Int.mul_assoc, ← cast, e0]; omega
      rw [e, folds]

/-- A power of 2 up to the sign bit of a word. -/
theorem least_bound (top : Nat) (h : top ≤ 63) : 0 < 2 ^ top ∧ 2 ^ top ≤ 9223372036854775808 := by
  refine ⟨Nat.two_pow_pos top, ?_⟩
  exact Nat.pow_le_pow_right (by decide) h

/-- The bits of a wrapped number read as the wrapped number. -/
theorem wrapped_bits (n : Int) (top low : Nat) (h : top ≤ 63) (e : (low : Int) = n % ((2 * 2 ^ top : Nat) : Int)) :
    toSigned (if low ≥ 2 ^ top then low + (18446744073709551616 - 2 * 2 ^ top) else low) = wrapped n (top + 1) := by
  obtain ⟨pos, bound⟩ := least_bound top h
  have high : (low : Int) < ((2 * 2 ^ top : Nat) : Int) := by rw [e]; exact Int.emod_lt_of_pos n (by omega)
  have power : 2 ^ (top + 1) = 2 * 2 ^ top := by rw [Nat.pow_succ, Nat.mul_comm]
  unfold wrapped toSigned
  simp only [Nat.add_sub_cancel]
  rw [power, ← e]
  generalize 2 ^ top = p at *
  split <;> split <;> split <;> omega

/-- With `fixed_wrap`, `wide_held` gives the low bits of the number, for a form of 64 bits at most. -/
theorem held_wrapped (w : Wide) (hw : w.Words) (isBelow : Bool) (top : Nat) (h : top ≤ 63) :
    held w isBelow top true = wrapped (signed isBelow w.value) (top + 1) := by
  unfold held
  simp only [Bool.true_eq_false, and_false, ↓reduceIte]
  exact wrapped_bits _ top _ h (low_bits w hw isBelow top h)

/-- A number of the form is the same after the wrap. -/
theorem wrapped_same (n : Int) (top : Nat) (low : -(2 ^ top : Nat) ≤ n) (high : n ≤ (2 ^ top : Nat) - 1) :
    wrapped n (top + 1) = n := by
  have pos := pow_pos_int top
  have power : 2 ^ (top + 1) = 2 * 2 ^ top := by rw [Nat.pow_succ, Nat.mul_comm]
  unfold wrapped
  simp only [Nat.add_sub_cancel]
  rw [power]
  by_cases neg : n < 0
  · have e : n % ((2 * 2 ^ top : Nat) : Int) = n + ((2 * 2 ^ top : Nat) : Int) := by
      rw [← Int.add_emod_right, Int.emod_eq_of_lt (by omega) (by omega)]
    rw [e]; split <;> omega
  · have e : n % ((2 * 2 ^ top : Nat) : Int) = n := Int.emod_eq_of_lt (by omega) (by omega)
    rw [e]; split <;> omega

/-- With `fixed_saturate`, `wide_held` gives the number, or the end of the form that it is past. -/
theorem held_saturated (w : Wide) (hw : w.Words) (isBelow : Bool) (top : Nat) (h : top ≤ 63) :
    held w isBelow top false = saturated (signed isBelow w.value) (top + 1) := by
  obtain ⟨pos, bound⟩ := least_bound top h
  have bits := low_bits w hw isBelow top h
  obtain ⟨ha, hb, hc⟩ := hw
  by_cases past : w.b ≠ 0 ∨ w.c ≠ 0 ∨ w.a > (if isBelow then 2 ^ top else 2 ^ top - 1)
  · unfold held saturated toSigned
    simp only [past, and_self, ↓reduceIte, Nat.add_sub_cancel]
    cases isBelow with
    | false =>
      simp only [Bool.false_eq_true, ↓reduceIte, signed, Wide.value] at *
      generalize 2 ^ top = p at *
      split <;> split <;> omega
    | true =>
      simp only [↓reduceIte, signed, Wide.value, wordLess, word] at *
      generalize 2 ^ top = p at *
      split <;> split <;> omega
  · have small : w.value = w.a := by simp only [Wide.value]; omega
    have inside : -((2 ^ top : Nat) : Int) ≤ signed isBelow w.value ∧
        signed isBelow w.value ≤ ((2 ^ top : Nat) : Int) - 1 := by
      rw [small]
      cases isBelow <;> simp only [Bool.false_eq_true, ↓reduceIte, signed] at * <;> omega
    rw [saturated_same _ _ (by simpa using inside.1) (by simpa using inside.2),
      ← wrapped_same _ top inside.1 inside.2]
    unfold held
    simp only [past, false_and, ↓reduceIte]
    exact wrapped_bits _ top _ h bits

/-- A form: its whole bits with the sign, and its bits below the point. -/
structure Form where
  whole : Nat
  part : Nat

/-- `fparith_form_whole`: one whole bit at least, and 2 to 64 bits in all. -/
def Form.Right (f : Form) : Prop := 1 ≤ f.whole ∧ 2 ≤ f.whole + f.part ∧ f.whole + f.part ≤ 64

/-- The `resize` of the standard. `n` counts parts of `2 ^ part`. It rounds to the form or cuts to it, and it saturates
or wraps. -/
def resize (n : Int) (part : Nat) (to : Form) (truncates wraps : Bool) : Int :=
  let raisedNumber := n * (2 ^ (to.part - part) : Nat)
  let roundedNumber := if truncates then roundDown raisedNumber (part - to.part) else roundEven raisedNumber (part - to.part)
  if wraps then wrapped roundedNumber (to.whole + to.part) else saturated roundedNumber (to.whole + to.part)

/-- `wide_resized`. -/
def resized (w : Wide) (isBelow : Bool) (part : Nat) (to : Form) (truncates wraps : Bool) : Int :=
  held (rounded (raised w (to.part - part)) (part - to.part) isBelow truncates) isBelow (to.whole + to.part - 1) wraps

/-- The sign goes over a product with a magnitude. -/
theorem signed_mul (isBelow : Bool) (m k : Nat) : signed isBelow (k * m) = signed isBelow m * (k : Int) := by
  cases isBelow
  · simp only [signed, Bool.false_eq_true, ↓reduceIte]
    rw [Int.natCast_mul, Int.mul_comm (k : Int) m]
  · simp only [signed, ↓reduceIte]
    rw [Int.natCast_mul, Int.mul_comm (k : Int) m, Int.neg_mul]

/-- `wide_resized` gives the `resize` of the standard, in each of the four styles. -/
theorem resized_value (w : Wide) (hw : w.Words) (isBelow : Bool) (part : Nat) (to : Form) (ht : to.Right)
    (truncates wraps : Bool)
    (room : 2 ^ (to.part - part) * w.value < 3138550867693340381917894711603833208051177722232017256448) :
    resized w isBelow part to truncates wraps = resize (signed isBelow w.value) part to truncates wraps := by
  obtain ⟨up, upWords⟩ := raised_value w hw (to.part - part) room
  rw [← up] at room
  have bits : to.whole + to.part - 1 + 1 = to.whole + to.part := by obtain ⟨_, _, _⟩ := ht; omega
  have top : to.whole + to.part - 1 ≤ 63 := by obtain ⟨_, _, _⟩ := ht; omega
  unfold resized resize
  simp only
  rw [← signed_mul, ← up]
  cases truncates with
  | false =>
    obtain ⟨value, words⟩ := rounded_even _ upWords (part - to.part) isBelow room
    cases wraps
    · rw [held_saturated _ words _ _ top, value, bits]; simp
    · rw [held_wrapped _ words _ _ top, value, bits]; simp
  | true =>
    obtain ⟨value, words⟩ := rounded_down _ upWords (part - to.part) isBelow room
    cases wraps
    · rw [held_saturated _ words _ _ top, value, bits]; simp
    · rw [held_wrapped _ words _ _ top, value, bits]; simp

end Fparith
