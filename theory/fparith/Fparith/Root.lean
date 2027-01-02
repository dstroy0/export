import Fparith.Exact

/-!
# fparith, the exact roots

`exact_root` takes two bits of the square for each bit of the root. The rest of the square stays beside the root.

- `bitAt_value`. `exact_bit` reads one bit of a magnitude.
- `rooted_state`, `root_exact`. The loop gives the whole root of each square of three words, and the rest of it.
- `root_unique`. One whole root alone has that bound. Thus the root of `arith_root_whole` is the same one.
- `froot_standard`, `rootRounded_near`, `rootRounded_down`. `fparith_root` rounds the exact root one time, and the
  nearest number is within a half.
-/

namespace Fparith

/-- `exact_bit`. -/
def bitAt (w : Wide) (at_ : Nat) : Nat :=
  (if at_ / 64 = 0 then w.a else if at_ / 64 = 1 then w.b else w.c) / 2 ^ (at_ % 64) % 2

/-- A bit of a word is the bit of the number, where more words lie above it. -/
theorem bit_low (word_ more t : Nat) (ht : t < 64) :
    (word_ + 18446744073709551616 * more) / 2 ^ t % 2 = word_ / 2 ^ t % 2 := by
  have whole : 18446744073709551616 * more = 2 ^ t * (2 * (2 ^ (63 - t) * more)) := by
    rw [← Nat.mul_assoc 2, ← Nat.pow_succ', ← Nat.mul_assoc, ← Nat.pow_add, show t + (63 - t).succ = 64 by omega]
  rw [whole, Nat.add_mul_div_left _ _ (Nat.two_pow_pos t)]
  omega

/-- A bit past a word is a bit of the words above it. -/
theorem bit_high (word_ more t : Nat) (hw : word_ < 18446744073709551616) :
    (word_ + 18446744073709551616 * more) / 2 ^ (64 + t) = more / 2 ^ t := by
  rw [Nat.pow_add, ← Nat.div_div_eq_div_mul]
  congr 1
  have e : (2 : Nat) ^ 64 = 18446744073709551616 := rfl
  rw [e]
  omega

/-- `exact_bit` reads the bit of the magnitude. -/
theorem bitAt_value (w : Wide) (hw : w.Words) (at_ : Nat) (h : at_ < 192) : bitAt w at_ = w.value / 2 ^ at_ % 2 := by
  obtain ⟨ha, hb, hc⟩ := hw
  have nested : w.value = w.a + 18446744073709551616 * (w.b + 18446744073709551616 * (w.c + 18446744073709551616 * 0)) := by
    simp only [Wide.value]; omega
  rw [nested]
  unfold bitAt
  by_cases h0 : at_ < 64
  · rw [ite_eq_left (by omega), Nat.mod_eq_of_lt h0, bit_low _ _ _ h0]
  · by_cases h1 : at_ < 128
    · rw [ite_eq_right (by omega), ite_eq_left (by omega)]
      have e : at_ = 64 + at_ % 64 := by omega
      conv => rhs; rw [e]
      rw [bit_high _ _ _ ha, bit_low _ _ _ (by omega)]
    · rw [ite_eq_right (by omega), ite_eq_right (by omega)]
      have e : at_ = 64 + (64 + at_ % 64) := by omega
      conv => rhs; rw [e]
      rw [bit_high _ _ _ ha, bit_high _ _ _ hb, bit_low _ _ _ (by omega)]

/-- `ExactRoot`. -/
structure Rooted where
  root : Wide
  left : Wide

/-- The loop of `exact_root` after `k` turns. -/
def rooted (square : Wide) : Nat → Rooted
  | 0 => ⟨⟨0, 0, 0⟩, ⟨0, 0, 0⟩⟩
  | k + 1 =>
    let now := rooted square k
    let left := grown (grown now.left (bitAt square (190 - 2 * k + 1))) (bitAt square (190 - 2 * k))
    let takes := grown (grown now.root 0) 1
    let fits := !below left takes
    ⟨grown now.root (if fits then 1 else 0), if fits then less left takes else left⟩

/-- After `k` turns, the square of the root and the rest make the top `2 * k` bits of the square. -/
theorem rooted_state (square : Wide) (hw : square.Words) : ∀ k : Nat, k ≤ 96 →
    (rooted square k).root.value * (rooted square k).root.value + (rooted square k).left.value =
        square.value / 2 ^ (192 - 2 * k) ∧
      (rooted square k).left.value ≤ 2 * (rooted square k).root.value ∧ (rooted square k).root.value < 2 ^ k ∧
      (rooted square k).root.Words ∧ (rooted square k).left.Words
  | 0, _ => by
    obtain ⟨ha, hb, hc⟩ := hw
    have none : square.value / 2 ^ (192 - 2 * 0) = 0 := by
      apply Nat.div_eq_of_lt
      simp only [Wide.value]
      have e : (2 : Nat) ^ (192 - 2 * 0) = 6277101735386680763835789423207666416102355444464034512896 := rfl
      rw [e]
      omega
    rw [none]
    simp [rooted, Wide.value, Wide.Words]
  | k + 1, h => by
    obtain ⟨parts, rest, small, rootWords, leftWords⟩ := rooted_state square hw k (by omega)
    have top : 2 ^ k ≤ 2 ^ 95 := Nat.pow_le_pow_right (by decide) (by omega)
    have power : 2 ^ (k + 1) = 2 * 2 ^ k := by rw [Nat.pow_succ, Nat.mul_comm]
    have b1 := bitAt_value square hw (190 - 2 * k + 1) (by omega)
    have b0 := bitAt_value square hw (190 - 2 * k) (by omega)
    have d1 : square.value / 2 ^ (192 - 2 * k) = square.value / 2 ^ (190 - 2 * k + 1) / 2 := by
      rw [Nat.div_div_eq_div_mul, ← Nat.pow_succ, show (190 - 2 * k + 1).succ = 192 - 2 * k by omega]
    have d0 : square.value / 2 ^ (190 - 2 * k + 1) = square.value / 2 ^ (190 - 2 * k) / 2 := by
      rw [Nat.div_div_eq_div_mul, ← Nat.pow_succ]
    have last : 192 - 2 * (k + 1) = 190 - 2 * k := by omega
    have hb1 : bitAt square (190 - 2 * k + 1) ≤ 1 := by rw [b1]; omega
    have hb0 : bitAt square (190 - 2 * k) ≤ 1 := by rw [b0]; omega
    have g1 := grown_value (rooted square k).left _ leftWords hb1 (room_of _ leftWords (by omega))
    have g2 := grown_value _ _ g1.2 hb0 (room_of _ g1.2 (by omega))
    have t1 := grown_value (rooted square k).root 0 rootWords (by omega) (room_of _ rootWords (by omega))
    have t2 := grown_value _ 1 t1.2 (by omega) (room_of _ t1.2 (by omega))
    have r0 := grown_value (rooted square k).root 0 rootWords (by omega) (room_of _ rootWords (by omega))
    have r1 := grown_value (rooted square k).root 1 rootWords (by omega) (room_of _ rootWords (by omega))
    have before := below_value _ _ g2.2 t2.2
    have square0 : ∀ r : Nat, (2 * r + 0) * (2 * r + 0) = 4 * (r * r) := by
      intro r; rw [Nat.add_zero, Nat.mul_mul_mul_comm]
    have square1 : ∀ r : Nat, (2 * r + 1) * (2 * r + 1) = 4 * (r * r) + 4 * r + 1 := by
      intro r
      have e : 2 * r * (2 * r) = 4 * (r * r) := Nat.mul_mul_mul_comm _ _ _ _
      rw [Nat.add_mul, Nat.mul_add, e]; omega
    rw [last, power]
    rw [d1, d0] at parts
    rw [d0] at b1
    simp only [rooted]
    rw [g2.1, g1.1, t2.1, t1.1] at before
    by_cases fits : below (grown (grown (rooted square k).left (bitAt square (190 - 2 * k + 1))) (bitAt square (190 - 2 * k)))
        (grown (grown (rooted square k).root 0) 1) = true
    · have order := before.mp fits
      simp only [fits, Bool.not_true, Bool.false_eq_true, ↓reduceIte]
      rw [r0.1, g2.1, g1.1, square0]
      refine ⟨?_, ?_, ?_, r0.2, g2.2⟩
      · generalize (rooted square k).root.value * (rooted square k).root.value = rr at *
        omega
      · omega
      · omega
    · have order : ¬ _ := fun lt => fits (before.mpr lt)
      have l := less_value _ _ g2.2 t2.2 (by rw [g2.1, g1.1, t2.1, t1.1]; omega)
      rw [g2.1, g1.1, t2.1, t1.1] at l
      have no : below (grown (grown (rooted square k).left (bitAt square (190 - 2 * k + 1))) (bitAt square (190 - 2 * k)))
        (grown (grown (rooted square k).root 0) 1) = false := by simpa using fits
      simp only [no, Bool.not_false, ↓reduceIte]
      rw [r1.1, l.1, square1]
      refine ⟨?_, ?_, ?_, r1.2, l.2⟩
      · generalize (rooted square k).root.value * (rooted square k).root.value = rr at *
        omega
      · omega
      · omega

/-- `exact_root` gives the whole root of each square of three words, and the rest of it. -/
theorem root_exact (square : Wide) (hw : square.Words) :
    (rooted square 96).root.value * (rooted square 96).root.value + (rooted square 96).left.value = square.value ∧
      (rooted square 96).root.value * (rooted square 96).root.value ≤ square.value ∧
      square.value < ((rooted square 96).root.value + 1) * ((rooted square 96).root.value + 1) := by
  obtain ⟨parts, rest, _, _, _⟩ := rooted_state square hw 96 (by omega)
  rw [show 192 - 2 * 96 = 0 from rfl, Nat.pow_zero, Nat.div_one] at parts
  refine ⟨parts, by omega, ?_⟩
  rw [Nat.add_mul, Nat.mul_add, Nat.one_mul, Nat.mul_one]
  generalize (rooted square 96).root.value * (rooted square 96).root.value = rr at *
  omega

/-- One whole root alone has the bound of `root_exact`. -/
theorem root_unique (s r t : Nat) (hr : r * r ≤ s ∧ s < (r + 1) * (r + 1)) (ht : t * t ≤ s ∧ s < (t + 1) * (t + 1)) :
    r = t := by
  rcases Nat.lt_trichotomy r t with less | same | more
  · have : (r + 1) * (r + 1) ≤ t * t := Nat.mul_le_mul less less
    omega
  · exact same
  · have : (t + 1) * (t + 1) ≤ r * r := Nat.mul_le_mul more more
    omega

/-- A magnitude of one word. -/
theorem words_one (n : Nat) (h : n < 18446744073709551616) : Wide.Words ⟨n, 0, 0⟩ :=
  ⟨h, Nat.zero_lt_succ _, Nat.zero_lt_succ _⟩

/-- `fparith_length` for two sides inside `2 ^ 62`, past one word. Where the sum fits one word, `arith_root_whole` has the
same bound, and by `root_unique` it is the same root. -/
def flength (x y : Int) : Nat := (rooted ⟨(dotExact x y x y).low, (dotExact x y x y).high, 0⟩ 96).root.value

/-- The length is the whole root of the exact sum of the two squares. -/
theorem flength_standard (x y : Int) (hx : Side x) (hy : Side y) :
    (flength x y * flength x y : Int) ≤ x * x + y * y ∧
      x * x + y * y < ((flength x y : Int) + 1) * ((flength x y : Int) + 1) := by
  obtain ⟨number, words, _⟩ := dotExact_number x y x y hx.number hy.number hx.number hy.number
  have h := root_exact ⟨(dotExact x y x y).low, (dotExact x y x y).high, 0⟩ ⟨words.1, words.2, Nat.zero_lt_succ _⟩
  have size : Wide.value ⟨(dotExact x y x y).low, (dotExact x y x y).high, 0⟩ = (dotExact x y x y).size := by
    simp only [Wide.value, Exact.size]; omega
  have square : ∀ n : Int, 0 ≤ n * n := by
    intro n
    rcases Int.le_total 0 n with up | down
    · exact Int.mul_nonneg up up
    · exact Int.mul_nonneg_of_nonpos_of_nonpos down down
  have sx := square x
  have sy := square y
  have value : ((dotExact x y x y).size : Int) = x * x + y * y := by
    unfold Exact.number signed at number
    split at number <;> omega
  rw [size] at h
  unfold flength
  rw [← value]
  exact ⟨by exact_mod_cast h.2.1, by exact_mod_cast h.2.2⟩

/-- The bits below the point that the root of a value of `part` bits has before its round to `to` bits. -/
def rootPart (part to : Nat) : Nat := if (part + 1) / 2 > to then (part + 1) / 2 else to + 1

/-- The whole root and the bit below it, which tells whether the square has more than the square of the root. -/
def rootWhole (n part to : Nat) : Nat :=
  let r := rooted (raised ⟨n, 0, 0⟩ (2 * rootPart part to - part)) 96
  2 * r.root.value + if r.left.value ≠ 0 then 1 else 0

/-- The root rounded one time, before the form of the call keeps it. -/
def rootRounded (n part to : Nat) (style : Style) : Int :=
  roundBy style (rootWhole n part to) (rootPart part to - to + 1)

/-- The square of `rootWhole` against the value. The value has an even count of bits below its point after the raise. -/
theorem rootWhole_square (n part to : Nat) (hn : n ≤ 9223372036854775808) (hp : part ≤ 63) (ht : to ≤ 63) :
    ∃ r : Nat, r * r ≤ 2 ^ (2 * rootPart part to - part) * n ∧ 2 ^ (2 * rootPart part to - part) * n < (r + 1) * (r + 1) ∧
      (rootWhole n part to = 2 * r ∧ r * r = 2 ^ (2 * rootPart part to - part) * n ∨
        rootWhole n part to = 2 * r + 1 ∧ r * r < 2 ^ (2 * rootPart part to - part) * n) := by
  have small : rootPart part to ≤ 64 := by unfold rootPart; split <;> omega
  have power : 2 ^ (2 * rootPart part to - part) ≤ 2 ^ 128 := Nat.pow_le_pow_right (by decide) (by omega)
  have room := Nat.mul_le_mul power hn
  have value : Wide.value ⟨n, 0, 0⟩ = n := by simp only [Wide.value]; omega
  obtain ⟨up, words⟩ := raised_value ⟨n, 0, 0⟩ (words_one n (by omega)) (2 * rootPart part to - part)
    (by rw [value]; omega)
  rw [value] at up
  obtain ⟨parts, low, high⟩ := root_exact _ words
  rw [up] at parts low high
  refine ⟨_, low, high, ?_⟩
  unfold rootWhole
  simp only
  generalize (rooted (raised ⟨n, 0, 0⟩ (2 * rootPart part to - part)) 96).left.value = l at *
  by_cases none : l = 0
  · exact Or.inl ⟨by simp [none], by omega⟩
  · exact Or.inr ⟨by simp [none], by omega⟩

/-- The nearest root is within a half of the exact root. `4 ^ d` times the value of the root is the square, and thus
the squares of the two middles enclose it. -/
theorem rootRounded_near (n part to : Nat) (hn : n ≤ 9223372036854775808) (hp : part ≤ 63) (ht : to ≤ 63) :
    let d := 2 ^ (rootPart part to - to)
    let s := 4 * (2 ^ (2 * rootPart part to - part) * n)
    ∃ r : Nat, rootRounded n part to .nearest = r ∧ s ≤ (d * (2 * r + 1)) * (d * (2 * r + 1)) ∧
      (r = 0 ∨ (d * (2 * r - 1)) * (d * (2 * r - 1)) ≤ s) := by
  intro d s
  obtain ⟨q, low, high, which⟩ := rootWhole_square n part to hn hp ht
  have more : 1 ≤ rootPart part to - to := by unfold rootPart; split <;> omega
  have even : d = 2 * 2 ^ (rootPart part to - to - 1) := by
    show 2 ^ (rootPart part to - to) = _
    rw [← Nat.pow_succ', show (rootPart part to - to - 1).succ = rootPart part to - to by omega]
  have step : 2 ^ (rootPart part to - to + 1) = 2 * d := by rw [Nat.pow_succ, Nat.mul_comm]
  have near := roundEven_near (rootWhole n part to : Int) (rootPart part to - to + 1)
  have whole : 0 ≤ rootRounded n part to .nearest := by
    unfold rootRounded
    rw [roundBy_nearest]
    unfold roundEven
    have q0 : (0 : Int) ≤ (rootWhole n part to : Int) / ((2 ^ (rootPart part to - to + 1) : Nat) : Int) :=
      Int.ediv_nonneg (Int.natCast_nonneg _) (Int.natCast_nonneg _)
    simp only
    split <;> omega
  have same : rootRounded n part to .nearest = roundEven (rootWhole n part to : Int) (rootPart part to - to + 1) := rfl
  obtain ⟨r, hr⟩ := Int.eq_ofNat_of_zero_le whole
  refine ⟨r, hr, ?_⟩
  rw [← same, hr, step] at near
  have cast : (((2 * d : Nat) : Int) * (r : Int)) = ((2 * (d * r) : Nat) : Int) := by
    rw [← Int.natCast_mul, Nat.mul_assoc]
  rw [cast] at near
  have square : 4 * (q * q) = (2 * q) * (2 * q) := (Nat.mul_mul_mul_comm 2 q 2 q).symm ▸ rfl
  have square1 : 4 * ((q + 1) * (q + 1)) = (2 * (q + 1)) * (2 * (q + 1)) := (Nat.mul_mul_mul_comm 2 (q + 1) 2 (q + 1)).symm ▸ rfl
  have top : d * (2 * r + 1) = 2 * (d * r) + d := by rw [Nat.mul_add, Nat.mul_one, Nat.mul_left_comm]
  constructor
  · rw [top]
    rcases which with ⟨w, exact_⟩ | ⟨w, _⟩
    · have h : 2 * q ≤ 2 * (d * r) + d := by omega
      have := Nat.mul_le_mul h h
      show 4 * _ ≤ _
      omega
    · have h : 2 * (q + 1) ≤ 2 * (d * r) + d := by omega
      have := Nat.mul_le_mul h h
      show 4 * _ ≤ _
      omega
  · by_cases none : r = 0
    · exact Or.inl none
    · right
      have bottom : d * (2 * r - 1) = 2 * (d * r) - d := by rw [Nat.mul_sub, Nat.mul_one, Nat.mul_left_comm]
      rw [bottom]
      have h : 2 * (d * r) - d ≤ 2 * q := by
        rcases which with ⟨w, _⟩ | ⟨w, _⟩ <;> omega
      have := Nat.mul_le_mul h h
      show _ ≤ 4 * _
      omega

/-- The root cut is the whole root in the form. -/
theorem rootRounded_down (n part to : Nat) (hn : n ≤ 9223372036854775808) (hp : part ≤ 63) (ht : to ≤ 63) :
    let d := 2 ^ (rootPart part to - to)
    let s := 2 ^ (2 * rootPart part to - part) * n
    ∃ r : Nat, rootRounded n part to .down = r ∧ rootRounded n part to .zero = r ∧
      (d * r) * (d * r) ≤ s ∧ s < (d * (r + 1)) * (d * (r + 1)) := by
  intro d s
  obtain ⟨q, low, high, which⟩ := rootWhole_square n part to hn hp ht
  have pos : 0 < d := Nat.two_pow_pos _
  have step : 2 ^ (rootPart part to - to + 1) = 2 * d := by rw [Nat.pow_succ, Nat.mul_comm]
  have cut : rootWhole n part to / (2 * d) = q / d := by
    rw [← Nat.div_div_eq_div_mul]
    congr 1
    rcases which with ⟨w, _⟩ | ⟨w, _⟩ <;> omega
  have parts := Nat.div_add_mod q d
  have rest := Nat.mod_lt q pos
  refine ⟨q / d, ?_, ?_, ?_, ?_⟩
  · show ((rootWhole n part to : Int) / ((2 ^ (rootPart part to - to + 1) : Nat) : Int)) = _
    rw [step, ← cut]; rfl
  · show ((rootWhole n part to : Int).tdiv ((2 ^ (rootPart part to - to + 1) : Nat) : Int)) = _
    rw [step, ← cut]; rfl
  · have h : d * (q / d) ≤ q := by omega
    exact Nat.le_trans (Nat.mul_le_mul h h) low
  · have h : q + 1 ≤ d * (q / d + 1) := by rw [Nat.mul_add, Nat.mul_one]; omega
    exact Nat.lt_of_lt_of_le high (Nat.mul_le_mul h h)

/-- The number of `fparith_root`, from the magnitude `n` of its value. -/
def froot (n part : Nat) (to : Form) (style : Style) (wraps : Bool) : Int :=
  let r := rooted (raised ⟨n, 0, 0⟩ (2 * rootPart part to.part - part)) 96
  let whole := grown r.root (if r.left.a ≠ 0 ∨ r.left.b ≠ 0 then 1 else 0)
  let number := exactShifted ⟨whole.a, whole.b, false⟩ (rootPart part to.part - to.part + 1) style wraps
  fresized number ⟨64 - to.part, to.part⟩ to style wraps

/-- The low bits of a number alone make the wrapped number. -/
theorem wrapped_fold (m n : Int) (bits : Nat) (h : m % ((2 ^ bits : Nat) : Int) = n % ((2 ^ bits : Nat) : Int)) :
    wrapped m bits = wrapped n bits := by
  unfold wrapped
  simp only [h]

/-- A number kept inside 64 bits and then inside a form is the number kept inside the form. -/
theorem kept_kept (n : Int) (bits : Nat) (h1 : 1 ≤ bits) (h : bits ≤ 64) (wraps : Bool) :
    (if wraps then wrapped (kept n wraps) bits else saturated (kept n wraps) bits) =
      if wraps then wrapped n bits else saturated n bits := by
  cases wraps with
  | false =>
    have small := power_le (bits - 1) (by omega)
    have pos := Nat.two_pow_pos (bits - 1)
    have e63 : ((2 ^ (64 - 1) : Nat) : Int) = 9223372036854775808 := rfl
    simp only [kept, Bool.false_eq_true, ↓reduceIte]
    unfold saturated
    rw [e63]
    generalize 2 ^ (bits - 1) = p at *
    (repeat' split) <;> omega
  | true =>
    have whole : ((2 ^ 64 : Nat) : Int) = ((2 ^ bits : Nat) : Int) * ((2 ^ (64 - bits) : Nat) : Int) := by
      rw [← Int.natCast_mul, ← Nat.pow_add, show bits + (64 - bits) = 64 by omega]
    have fold : wrapped n 64 % ((2 ^ bits : Nat) : Int) = n % ((2 ^ bits : Nat) : Int) := by
      have parts := Int.mul_ediv_add_emod n ((2 ^ 64 : Nat) : Int)
      unfold wrapped
      simp only
      split
      · have e : n % ((2 ^ 64 : Nat) : Int) - ((2 ^ 64 : Nat) : Int) =
            n + ((2 ^ bits : Nat) : Int) * (((2 ^ (64 - bits) : Nat) : Int) * (-(n / ((2 ^ 64 : Nat) : Int)) - 1)) := by
          rw [← Int.mul_assoc, ← whole, Int.mul_sub, Int.mul_neg, Int.mul_one]; omega
        rw [e, Int.add_mul_emod_self_left]
      · have e : n % ((2 ^ 64 : Nat) : Int) =
            n + ((2 ^ bits : Nat) : Int) * (((2 ^ (64 - bits) : Nat) : Int) * (-(n / ((2 ^ 64 : Nat) : Int)))) := by
          rw [← Int.mul_assoc, ← whole, Int.mul_neg]; omega
        rw [e, Int.add_mul_emod_self_left]
    simp only [kept, ↓reduceIte]
    exact wrapped_fold _ _ _ fold

/-- A kept number is a number of 64 bits. -/
theorem kept_number (n : Int) (wraps : Bool) : Number (kept n wraps) := by
  have e63 : ((2 ^ (64 - 1) : Nat) : Int) = 9223372036854775808 := rfl
  have s := saturated_range n 64
  have w := wrapped_range n 64 (by decide)
  rw [e63] at s w
  cases wraps
  · simp only [kept, Bool.false_eq_true, ↓reduceIte]; exact ⟨by omega, by omega⟩
  · simp only [kept, ↓reduceIte]; exact ⟨by omega, by omega⟩

/-- `fparith_root` is the exact root with one round, kept inside the form. -/
theorem froot_standard (n part : Nat) (to : Form) (hn : n ≤ 9223372036854775808) (hp : part ≤ 63) (ht : to.Right)
    (style : Style) (wraps : Bool) :
    froot n part to style wraps =
      if wraps then wrapped (rootRounded n part to.part style) (to.whole + to.part)
      else saturated (rootRounded n part to.part style) (to.whole + to.part) := by
  have pt := ht.part_le
  have small : rootPart part to.part ≤ 64 := by unfold rootPart; split <;> omega
  have down : rootPart part to.part - to.part ≤ 32 := by unfold rootPart; split <;> omega
  have power : 2 ^ (2 * rootPart part to.part - part) ≤ 2 ^ 128 := Nat.pow_le_pow_right (by decide) (by omega)
  have room := Nat.mul_le_mul power hn
  have value : Wide.value ⟨n, 0, 0⟩ = n := by simp only [Wide.value]; omega
  obtain ⟨_, words⟩ := raised_value ⟨n, 0, 0⟩ (words_one n (by omega)) (2 * rootPart part to.part - part)
    (by rw [value]; omega)
  obtain ⟨_, rest, size, rootWords, leftWords⟩ := rooted_state _ words 96 (by omega)
  have bound : (2 : Nat) ^ 96 = 79228162514264337593543950336 := rfl
  have some : ((rooted (raised ⟨n, 0, 0⟩ (2 * rootPart part to.part - part)) 96).left.a ≠ 0 ∨
      (rooted (raised ⟨n, 0, 0⟩ (2 * rootPart part to.part - part)) 96).left.b ≠ 0) ↔
      (rooted (raised ⟨n, 0, 0⟩ (2 * rootPart part to.part - part)) 96).left.value ≠ 0 := by
    obtain ⟨_, _, _⟩ := leftWords
    have l : (rooted (raised ⟨n, 0, 0⟩ (2 * rootPart part to.part - part)) 96).left.value =
      (rooted (raised ⟨n, 0, 0⟩ (2 * rootPart part to.part - part)) 96).left.a + _ + _ := rfl
    omega
  unfold froot
  simp only
  have same : (if (rooted (raised ⟨n, 0, 0⟩ (2 * rootPart part to.part - part)) 96).left.a ≠ 0 ∨
      (rooted (raised ⟨n, 0, 0⟩ (2 * rootPart part to.part - part)) 96).left.b ≠ 0 then 1 else 0) =
      (if (rooted (raised ⟨n, 0, 0⟩ (2 * rootPart part to.part - part)) 96).left.value ≠ 0 then 1 else 0) := by
    simp only [some]
  rw [same]
  have g := grown_value (rooted (raised ⟨n, 0, 0⟩ (2 * rootPart part to.part - part)) 96).root
    (if (rooted (raised ⟨n, 0, 0⟩ (2 * rootPart part to.part - part)) 96).left.value ≠ 0 then 1 else 0) rootWords
    (by split <;> omega) (room_of _ rootWords (by omega))
  have whole : (grown (rooted (raised ⟨n, 0, 0⟩ (2 * rootPart part to.part - part)) 96).root
      (if (rooted (raised ⟨n, 0, 0⟩ (2 * rootPart part to.part - part)) 96).left.value ≠ 0 then 1 else 0)).value =
      rootWhole n part to.part := g.1
  generalize grown (rooted (raised ⟨n, 0, 0⟩ (2 * rootPart part to.part - part)) 96).root
    (if (rooted (raised ⟨n, 0, 0⟩ (2 * rootPart part to.part - part)) 96).left.value ≠ 0 then 1 else 0) = w at *
  obtain ⟨gv, ga, gb, gc⟩ := g
  have limit : w.value < 340282366920938463463374607431768211456 := by rw [gv]; split <;> omega
  have number : Exact.number ⟨w.a, w.b, false⟩ = (rootWhole n part to.part : Int) := by
    rw [← whole]
    unfold Wide.value at limit ⊢
    simp only [Exact.number, Exact.size, signed, Bool.false_eq_true, ↓reduceIte]
    omega
  rw [exactShifted_value _ ⟨ga, gb⟩ _ (by omega), number]
  have held := kept_number (roundBy style (rootWhole n part to.part : Int) (rootPart part to.part - to.part + 1)) wraps
  rw [fresized_standard _ held _ _ ht]
  have none : ∀ m : Int, roundBy style (m * ((2 ^ (to.part - to.part) : Nat) : Int)) (to.part - to.part) = m := by
    intro m
    rw [Nat.sub_self, Nat.pow_zero]
    cases style <;> simp [roundBy, quotientBy, Int.emod_one]
  unfold resize
  simp only
  rw [none]
  exact kept_kept _ _ (by obtain ⟨_, _, _⟩ := ht; omega) ht.2.2 wraps

end Fparith
