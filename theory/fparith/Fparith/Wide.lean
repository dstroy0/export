/-!
# fparith, the magnitudes of three words

`fparith.c` holds an exact result as a magnitude of three words of 64 bits. Each definition here has the steps of the C
function of its name, on words that are natural numbers below `2 ^ 64`. Each theorem gives the number that the three
words make after the step.

- `grown_value`. Two times the magnitude, and the bit that comes in.
- `halved_value`. The half of the magnitude, rounded down.
- `next_value`, `sum_value`, `less_value`. One more, the sum, and the difference.
- `below_value`. The order of two magnitudes.
- `product_value`. The product of two words.
-/

namespace Fparith

/-- A magnitude: its low word `a`, its middle word `b` and its high word `c`. -/
structure Wide where
  a : Nat
  b : Nat
  c : Nat

/-- The number that the three words make. -/
def Wide.value (w : Wide) : Nat :=
  w.a + 18446744073709551616 * w.b + 340282366920938463463374607431768211456 * w.c

/-- Each word is a word of 64 bits. -/
def Wide.Words (w : Wide) : Prop :=
  w.a < 18446744073709551616 ∧ w.b < 18446744073709551616 ∧ w.c < 18446744073709551616

/-- The low 64 bits of a number, as a word of the C has them. -/
def word (n : Nat) : Nat := n % 18446744073709551616

/-- `wide_grown`. A word moved one bit up has the bit 0 free, and the or puts the bit there. -/
def grown (w : Wide) (bit : Nat) : Wide :=
  ⟨word (w.a * 2) + bit, word (w.b * 2) + w.a / 9223372036854775808, word (w.c * 2) + w.b / 9223372036854775808⟩

/-- `wide_halved`. A word moved 63 bits up leaves its low bit alone, and the or puts it over the half below. -/
def halved (w : Wide) : Wide :=
  ⟨w.a / 2 + word (w.b * 9223372036854775808), w.b / 2 + word (w.c * 9223372036854775808), w.c / 2⟩

/-- `wide_next`. -/
def next (w : Wide) (more : Nat) : Wide :=
  let low := word (w.a + more)
  let first := if low < more then 1 else 0
  let middle := word (w.b + first)
  let second := if middle < first then 1 else 0
  ⟨low, middle, word (w.c + second)⟩

/-- `wide_sum`. -/
def sum (x y : Wide) : Wide :=
  let low := word (x.a + y.a)
  let first := if low < x.a then 1 else 0
  let middle := word (x.b + y.b)
  let second := if middle < x.b then 1 else 0
  let carried := word (middle + first)
  let third := if carried < first then 1 else 0
  ⟨low, carried, word (x.c + y.c + second + third)⟩

/-- `wide_below`. -/
def below (x y : Wide) : Bool :=
  decide (x.c < y.c ∨ (x.c = y.c ∧ (x.b < y.b ∨ (x.b = y.b ∧ x.a < y.a))))

/-- The difference of two words, which wraps below 0. -/
def wordLess (x y : Nat) : Nat := word (x + 18446744073709551616 - y)

/-- `wide_less`. -/
def less (x y : Wide) : Wide :=
  let first := if x.a < y.a then 1 else 0
  let second := if x.b < y.b ∨ (x.b = y.b ∧ first ≠ 0) then 1 else 0
  ⟨wordLess x.a y.a, wordLess (wordLess x.b y.b) first, wordLess (wordLess x.c y.c) second⟩

/-- `wide_product`, by the halves of 32 bits of each word. -/
def product (x y : Nat) : Wide :=
  let low := (x % 4294967296) * (y % 4294967296)
  let left := (x / 4294967296) * (y % 4294967296)
  let right := (x % 4294967296) * (y / 4294967296)
  let high := (x / 4294967296) * (y / 4294967296)
  let middle := low / 4294967296 + left % 4294967296 + right % 4294967296
  ⟨word (middle * 4294967296) + low % 4294967296,
    high + left / 4294967296 + right / 4294967296 + middle / 4294967296, 0⟩

/-- Two times a magnitude below `2 ^ 191`, and the bit. -/
theorem grown_value (w : Wide) (bit : Nat) (hw : w.Words) (hbit : bit ≤ 1) (room : w.c < 9223372036854775808) :
    (grown w bit).value = 2 * w.value + bit ∧ (grown w bit).Words := by
  obtain ⟨ha, hb, hc⟩ := hw
  simp only [grown, Wide.value, Wide.Words, word]
  omega

/-- The half of a magnitude, rounded down. -/
theorem halved_value (w : Wide) (hw : w.Words) :
    (halved w).value = w.value / 2 ∧ (halved w).Words := by
  obtain ⟨ha, hb, hc⟩ := hw
  simp only [halved, Wide.value, Wide.Words, word]
  omega

/-- The low bit of the low word is the low bit of the magnitude. -/
theorem low_bit (w : Wide) : w.a % 2 = w.value % 2 := by
  simp only [Wide.value]
  omega

/-- One more, or none. -/
theorem next_value (w : Wide) (more : Nat) (hw : w.Words) (hmore : more ≤ 1) (room : w.c < 9223372036854775808) :
    (next w more).value = w.value + more ∧ (next w more).Words := by
  obtain ⟨ha, hb, hc⟩ := hw
  simp only [next, Wide.value, Wide.Words, word]
  by_cases h1 : (w.a + more) % 18446744073709551616 < more <;> simp only [h1, ↓reduceIte]
  · by_cases h2 : (w.b + 1) % 18446744073709551616 < 1 <;> simp only [h2, ↓reduceIte] <;> omega
  · by_cases h2 : (w.b + 0) % 18446744073709551616 < 0 <;> simp only [h2, ↓reduceIte] <;> omega

/-- The sum of two magnitudes below `2 ^ 191`. -/
theorem sum_value (x y : Wide) (hx : x.Words) (hy : y.Words) (rx : x.c < 9223372036854775808)
    (ry : y.c < 9223372036854775807) : (sum x y).value = x.value + y.value ∧ (sum x y).Words := by
  obtain ⟨xa, xb, xc⟩ := hx
  obtain ⟨ya, yb, yc⟩ := hy
  simp only [sum, Wide.value, Wide.Words, word]
  by_cases h1 : (x.a + y.a) % 18446744073709551616 < x.a <;>
    by_cases h2 : (x.b + y.b) % 18446744073709551616 < x.b <;> simp only [h1, h2, ↓reduceIte]
  · by_cases h3 : ((x.b + y.b) % 18446744073709551616 + 1) % 18446744073709551616 < 1 <;>
      simp only [h3, ↓reduceIte] <;> omega
  · by_cases h3 : ((x.b + y.b) % 18446744073709551616 + 1) % 18446744073709551616 < 1 <;>
      simp only [h3, ↓reduceIte] <;> omega
  · by_cases h3 : ((x.b + y.b) % 18446744073709551616 + 0) % 18446744073709551616 < 0 <;>
      simp only [h3, ↓reduceIte] <;> omega
  · by_cases h3 : ((x.b + y.b) % 18446744073709551616 + 0) % 18446744073709551616 < 0 <;>
      simp only [h3, ↓reduceIte] <;> omega

/-- The order of two magnitudes is the order of their numbers. -/
theorem below_value (x y : Wide) (hx : x.Words) (hy : y.Words) : below x y = true ↔ x.value < y.value := by
  obtain ⟨xa, xb, xc⟩ := hx
  obtain ⟨ya, yb, yc⟩ := hy
  simp only [below, Wide.value, decide_eq_true_eq]
  omega

/-- The difference of a magnitude and one that is not above it. -/
theorem less_value (x y : Wide) (hx : x.Words) (hy : y.Words) (order : y.value ≤ x.value) :
    (less x y).value = x.value - y.value ∧ (less x y).Words := by
  obtain ⟨xa, xb, xc⟩ := hx
  obtain ⟨ya, yb, yc⟩ := hy
  simp only [Wide.value] at order
  simp only [less, wordLess, Wide.value, Wide.Words, word]
  by_cases h1 : x.a < y.a <;> simp only [h1, ↓reduceIte]
  · by_cases h2 : x.b < y.b ∨ x.b = y.b ∧ 1 ≠ 0 <;> simp only [h2, ↓reduceIte] <;> omega
  · by_cases h2 : x.b < y.b ∨ x.b = y.b ∧ 0 ≠ 0 <;> simp only [h2, ↓reduceIte] <;> omega

/-- The product of two words, whole. -/
theorem product_value (x y : Nat) (hx : x < 18446744073709551616) (hy : y < 18446744073709551616) :
    (product x y).value = x * y ∧ (product x y).Words := by
  have hxl : x % 4294967296 < 4294967296 := Nat.mod_lt _ (by decide)
  have hyl : y % 4294967296 < 4294967296 := Nat.mod_lt _ (by decide)
  have hxh : x / 4294967296 < 4294967296 := by omega
  have hyh : y / 4294967296 < 4294967296 := by omega
  have split : x * y = (x % 4294967296) * (y % 4294967296) + 4294967296 * ((x / 4294967296) * (y % 4294967296)) +
      4294967296 * ((x % 4294967296) * (y / 4294967296)) +
      18446744073709551616 * ((x / 4294967296) * (y / 4294967296)) := by
    have ex : x = 4294967296 * (x / 4294967296) + x % 4294967296 := (Nat.div_add_mod x 4294967296).symm
    have ey : y = 4294967296 * (y / 4294967296) + y % 4294967296 := (Nat.div_add_mod y 4294967296).symm
    generalize x / 4294967296 = xh at *
    generalize x % 4294967296 = xl at *
    generalize y / 4294967296 = yh at *
    generalize y % 4294967296 = yl at *
    subst ex ey
    simp only [Nat.mul_add, Nat.add_mul]
    have e1 : 4294967296 * xh * (4294967296 * yh) = 18446744073709551616 * (xh * yh) := by
      rw [Nat.mul_mul_mul_comm]
    have e2 : 4294967296 * xh * yl = 4294967296 * (xh * yl) := Nat.mul_assoc _ _ _
    have e3 : xl * (4294967296 * yh) = 4294967296 * (xl * yh) := Nat.mul_left_comm _ _ _
    omega
  have bound : ∀ p q : Nat, p < 4294967296 → q < 4294967296 → p * q ≤ 18446744065119617025 := by
    intro p q hp hq
    have h := Nat.mul_le_mul (Nat.le_of_lt_succ hp) (Nat.le_of_lt_succ hq)
    exact h
  have b1 := bound _ _ hxl hyl
  have b2 := bound _ _ hxh hyl
  have b3 := bound _ _ hxl hyh
  have b4 := bound _ _ hxh hyh
  have whole : x * y < 340282366920938463463374607431768211456 := by
    have h := Nat.mul_lt_mul'' hx hy
    exact h
  simp only [product, Wide.value, Wide.Words, word]
  rw [split] at whole ⊢
  generalize (x % 4294967296) * (y % 4294967296) = p1 at *
  generalize (x / 4294967296) * (y % 4294967296) = p2 at *
  generalize (x % 4294967296) * (y / 4294967296) = p3 at *
  generalize (x / 4294967296) * (y / 4294967296) = p4 at *
  omega

end Fparith
