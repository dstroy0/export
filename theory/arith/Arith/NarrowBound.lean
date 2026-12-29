import Arith.Near32
import Arith.HypotBound
import Arith.CbrtBound
import Arith.PowBound
import Arith.LogFamily
import Arith.ArcBound
import Mathlib.Analysis.Complex.ExponentialBounds

/-!
# arith, the error of the float forms

Each `_f32` function of `arith.c` narrows the result of its double form to a float. The theorems of the double forms
bound the error of the double. This file adds the error of the narrowing to each.

- `narrow_near`. The narrowing of finite double bits, at most the greatest finite float in size, lies within the size
  times `2 ^ -24`, plus `2 ^ -150`, of the value.
- `narrow_of`. A double within `d` of a real `G` gives a float within `d + (|G| + d) * 2 ^ -24 + 2 ^ -150` of `G`.
- `range32`. A finite float is below `2 ^ 128` in size, and it is 0 or at least `2 ^ -149`.
- `rootF32_bound`, `cbrtF32_bound`, `hypotF32_bound`. The roots and the length.
- `sinF32_bound`, `cosF32_bound`, `tanF32_bound`. The functions of an angle.
- `expF32_bound`, `logF32_bound`, `log2F32_bound`, `powF32_bound`. The exponential, the logarithms and the power.
- `atanF32_bound`, `asinF32_bound`, `acosF32_bound`, `atan2F32_bound`. The arcs.
-/

namespace Arith.NarrowBound

open Arith Arith.Exact Arith.Real Arith.F32
open Arith.Near (magnitude)

/-- A power of two in the reals is twice the power below it. -/
theorem twice (k : ℤ) : (2 : ℝ) ^ (k + 1) = 2 * (2 : ℝ) ^ k := by
  rw [zpow_add₀ (by norm_num), zpow_one]
  ring

/-- The narrowing of finite double bits, at most the greatest finite float in size, gives finite float bits below
`2 ^ 32`. Their value lies within the size times `2 ^ -24`, plus `2 ^ -150`, of the double. -/
theorem narrow_near (y : Nat) (fin : binary64.finite y = true)
    (big : magnitude (binary64.value y) ≤ Near32.greatest) :
    binary32.finite (Functions.narrow y) = true ∧ Functions.narrow y < 2 ^ 32 ∧
      |(binary32.value (Functions.narrow y) : ℝ) - (binary64.value y : ℝ)| ≤
        |(binary64.value y : ℝ)| * (2 : ℝ) ^ (-24 : ℤ) + (2 : ℝ) ^ (-150 : ℤ) := by
  obtain ⟨nan, inf⟩ := F32.not_special binary64 y fin
  have u0 : (0 : ℝ) < (2 : ℝ) ^ (-24 : ℤ) := by positivity
  have t0 : (0 : ℝ) < (2 : ℝ) ^ (-150 : ℤ) := by positivity
  by_cases hq : binary64.value y = 0
  · have z := zero_of_value y hq
    have eq : Functions.narrow y = binary32.zero (binary64.sign y) := by
      unfold Functions.narrow Format.convert
      simp only [nan, inf, z, Bool.false_eq_true, ↓reduceIte]
    rw [eq, zero_encode binary32 _ (by rw [Exact32.maxScale, Exact32.minScale]; decide), Exact32.minScale]
    obtain ⟨efin, -, eval, ebound⟩ := Exact32.encode_value (binary64.sign y) 0 (-149) (by decide) (by decide)
      (by decide) (Or.inr rfl)
    refine ⟨efin, ebound, ?_⟩
    rw [eval, hq]
    simp only [Nat.cast_zero, mul_zero, zero_mul, Rat.cast_zero, sub_zero, abs_zero, zero_add]
    exact t0.le
  · have nz : binary64.isZero y = false := by
      cases h : binary64.isZero y
      · rfl
      · exact absurd (Remainder.zero_value y h) hq
    have eq : Functions.narrow y = binary32.round (binary64.value y) := by
      unfold Functions.narrow Format.convert
      simp only [nan, inf, nz, Bool.false_eq_true, ↓reduceIte]
    rw [eq]
    generalize binary64.value y = q at hq big ⊢
    obtain ⟨f, b, -⟩ := Near32.round_near q hq big
    obtain ⟨n1, n2⟩ := Near32.near_abs q hq big
    have step := Near32.quantum_pow (magnitude q) (Near.magnitude_pos q hq)
    have c1 : ((2 * (binary32.value (binary32.round q) - q) : Rat) : ℝ) ≤
        ((magnitude q * pow2 (-23) + pow2 (-149) : Rat) : ℝ) := by exact_mod_cast Rat.le_trans n1 step
    have c2 : ((2 * (q - binary32.value (binary32.round q)) : Rat) : ℝ) ≤
        ((magnitude q * pow2 (-23) + pow2 (-149) : Rat) : ℝ) := by exact_mod_cast Rat.le_trans n2 step
    push_cast at c1 c2
    rw [pow2_real, pow2_real, magnitude_real, show (-23 : ℤ) = -24 + 1 by norm_num,
      show (-149 : ℤ) = -150 + 1 by norm_num, twice, twice] at c1 c2
    refine ⟨f, b, ?_⟩
    generalize (2 : ℝ) ^ (-24 : ℤ) = u at c1 c2 u0 ⊢
    generalize (2 : ℝ) ^ (-150 : ℤ) = t at c1 c2 t0 ⊢
    rw [abs_le]
    constructor <;> nlinarith

/-- A real at most `2 ^ 127` in size, as a rational, is at most the greatest finite float. -/
theorem big_ok (q : Rat) (hi : |(q : ℝ)| ≤ (2 : ℝ) ^ (127 : ℤ)) : magnitude q ≤ Near32.greatest := by
  have h : ((magnitude q : Rat) : ℝ) ≤ ((pow2 127 : Rat) : ℝ) := by
    rw [pow2_real, magnitude_real]
    exact hi
  exact Rat.le_trans (by exact_mod_cast h) Near32.pow127_le

/-- Finite double bits within `d` of a real `G`, with `|G| + d` at most `2 ^ 127`, narrow to finite float bits below
`2 ^ 32`. The float lies within `d + (|G| + d) * 2 ^ -24 + 2 ^ -150` of `G`. -/
theorem narrow_of (g : Nat) (G d : ℝ) (fin : binary64.finite g = true) (near : |(binary64.value g : ℝ) - G| ≤ d)
    (size : |G| + d ≤ (2 : ℝ) ^ (127 : ℤ)) :
    binary32.finite (Functions.narrow g) = true ∧ Functions.narrow g < 2 ^ 32 ∧
      |(binary32.value (Functions.narrow g) : ℝ) - G| ≤ d + (|G| + d) / 2 ^ 24 + 1 / 2 ^ 150 := by
  have top : |(binary64.value g : ℝ)| ≤ |G| + d := by
    have := abs_add_le ((binary64.value g : ℝ) - G) G
    rw [sub_add_cancel] at this
    linarith
  obtain ⟨f, b, h⟩ := narrow_near g fin (big_ok _ (le_trans top size))
  refine ⟨f, b, ?_⟩
  have e1 : (2 : ℝ) ^ (-24 : ℤ) = 1 / 2 ^ 24 := by norm_num
  have e2 : (2 : ℝ) ^ (-150 : ℤ) = 1 / 2 ^ 150 := by norm_num
  rw [e1, e2] at h
  have tri := abs_add_le ((binary32.value (Functions.narrow g) : ℝ) - (binary64.value g : ℝ))
    ((binary64.value g : ℝ) - G)
  rw [sub_add_sub_cancel] at tri
  have grow : |(binary64.value g : ℝ)| * (1 / 2 ^ 24) ≤ (|G| + d) / 2 ^ 24 := by
    rw [div_eq_mul_one_div (|G| + d)]
    exact mul_le_mul_of_nonneg_right top (by positivity)
  linarith

/-- Finite float bits hold a value below `2 ^ 128` in size. The value is 0 or at least `2 ^ -149` in size. -/
theorem range32 (x : Nat) (fin : binary32.finite x = true) :
    |(binary32.value x : ℝ)| ≤ (2 : ℝ) ^ (128 : ℤ) ∧
      (binary32.value x ≠ 0 → (2 : ℝ) ^ (-149 : ℤ) ≤ |(binary32.value x : ℝ)|) := by
  obtain ⟨hm, lo, hi, -⟩ := parts32 x fin
  have size : |(binary32.value x : ℝ)| = (binary32.significand x : ℝ) * (2 : ℝ) ^ (binary32.scale x) := by
    rw [value32]
    push_cast
    rw [pow2_real, abs_mul, abs_mul, abs_of_pos (show (0 : ℝ) < (2 : ℝ) ^ (binary32.scale x) by positivity),
      Nat.abs_cast]
    have : |((signOf (binary32.sign x) : Rat) : ℝ)| = 1 := by
      unfold signOf
      split <;> simp
    rw [this, one_mul]
  have p : (0 : ℝ) < (2 : ℝ) ^ (binary32.scale x) := by positivity
  constructor
  · rw [size]
    have a : (binary32.significand x : ℝ) ≤ (2 : ℝ) ^ (24 : ℤ) := by
      have : (binary32.significand x : ℝ) ≤ ((2 ^ 24 : ℕ) : ℝ) := by exact_mod_cast hm.le
      refine le_trans this ?_
      norm_num
    have b : (2 : ℝ) ^ (binary32.scale x) ≤ (2 : ℝ) ^ (104 : ℤ) := zpow_le_zpow_right₀ (by norm_num) hi
    calc (binary32.significand x : ℝ) * (2 : ℝ) ^ (binary32.scale x)
        ≤ (2 : ℝ) ^ (24 : ℤ) * (2 : ℝ) ^ (104 : ℤ) := mul_le_mul a b p.le (by positivity)
      _ = (2 : ℝ) ^ (128 : ℤ) := by rw [← zpow_add₀ (by norm_num)]; norm_num
  · intro nz
    rw [size]
    have pos : 1 ≤ binary32.significand x := by
      rcases Nat.eq_zero_or_pos (binary32.significand x) with h | h
      · exact absurd (by rw [value32, h]; simp) nz
      · exact h
    have a : (1 : ℝ) ≤ (binary32.significand x : ℝ) := by exact_mod_cast pos
    have b : (2 : ℝ) ^ (-149 : ℤ) ≤ (2 : ℝ) ^ (binary32.scale x) := zpow_le_zpow_right₀ (by norm_num) lo
    nlinarith

/-- `arith_root_f32` of finite float bits of a value above 0 is finite and below `2 ^ 32`. It lies within
`2 ^ -24 + 2 ^ -49` of the real root, times the root, plus `2 ^ -150`. -/
theorem rootF32_bound (v : Nat) (fv : binary32.finite v = true) (pos : 0 < binary32.value v) :
    binary32.finite (Functions.rootF32 v) = true ∧ Functions.rootF32 v < 2 ^ 32 ∧
      |(binary32.value (Functions.rootF32 v) : ℝ) - Real.sqrt (binary32.value v)| ≤
        (1 / 2 ^ 24 + 1 / 2 ^ 49) * Real.sqrt (binary32.value v) + 1 / 2 ^ 150 := by
  obtain ⟨wf, wv, wb⟩ := widen_value v fv
  obtain ⟨gf, -, near⟩ := RootBound.root_bound (Functions.widen v) wb wf (by rw [wv]; exact pos)
  rw [wv] at near
  have top := (range32 v fv).1
  have s0 := Real.sqrt_nonneg (binary32.value v : ℝ)
  have st : Real.sqrt (binary32.value v : ℝ) ≤ 2 ^ 64 := by
    rw [Real.sqrt_le_left (by norm_num)]
    refine le_trans (le_abs_self _) (le_trans top ?_)
    norm_num
  rw [show (2 : ℝ) ^ (-50 : ℤ) = 1 / 2 ^ 50 by norm_num] at near
  unfold Functions.rootF32
  generalize Real.sqrt (binary32.value v : ℝ) = S at near s0 st ⊢
  obtain ⟨f, b, h⟩ := narrow_of _ S _ gf near (by
    rw [abs_of_nonneg s0]
    norm_num
    linarith)
  refine ⟨f, b, le_trans h ?_⟩
  rw [abs_of_nonneg s0]
  nlinarith

/-- The cube root of a real from 0 to `2 ^ 128` is at most `2 ^ 43`. -/
theorem cube_top (x : ℝ) (h0 : 0 ≤ x) (h : x ≤ (2 : ℝ) ^ (128 : ℤ)) : x ^ ((1 : ℝ) / 3) ≤ 2 ^ 43 := by
  have cube : (((2 : ℝ) ^ 43) ^ 3) ^ ((1 : ℝ) / 3) = 2 ^ 43 := by
    have := Real.pow_rpow_inv_natCast (show (0 : ℝ) ≤ 2 ^ 43 by positivity) (show (3 : ℕ) ≠ 0 by norm_num)
    rw [one_div]
    exact_mod_cast this
  rw [← cube]
  refine Real.rpow_le_rpow h0 (le_trans h ?_) (by norm_num)
  norm_num

/-- `arith_cbrt_f32` of finite float bits of a value other than 0 is finite and below `2 ^ 32`. It lies within
`2 ^ -24 + 2 ^ -47` of the real cube root, times the size of that root, plus `2 ^ -150`. -/
theorem cbrtF32_bound (v : Nat) (fv : binary32.finite v = true) (nz : binary32.value v ≠ 0) :
    binary32.finite (Functions.cbrtF32 v) = true ∧ Functions.cbrtF32 v < 2 ^ 32 ∧
      |(binary32.value (Functions.cbrtF32 v) : ℝ) -
          (if binary32.value v < 0 then -(|(binary32.value v : ℝ)| ^ ((1 : ℝ) / 3))
            else |(binary32.value v : ℝ)| ^ ((1 : ℝ) / 3))| ≤
        (1 / 2 ^ 24 + 1 / 2 ^ 47) * |(binary32.value v : ℝ)| ^ ((1 : ℝ) / 3) + 1 / 2 ^ 150 := by
  obtain ⟨wf, wv, wb⟩ := widen_value v fv
  obtain ⟨gf, -, near⟩ := CbrtBound.cbrt_bound (Functions.widen v) wb wf (by rw [wv]; exact nz)
  rw [wv] at near
  have ct := cube_top |(binary32.value v : ℝ)| (abs_nonneg _) (range32 v fv).1
  have c0 : (0 : ℝ) ≤ |(binary32.value v : ℝ)| ^ ((1 : ℝ) / 3) := by positivity
  rw [show (2 : ℝ) ^ (-48 : ℤ) = 1 / 2 ^ 48 by norm_num] at near
  unfold Functions.cbrtF32
  generalize |(binary32.value v : ℝ)| ^ ((1 : ℝ) / 3) = C at near ct c0 ⊢
  have size : |(if binary32.value v < 0 then -C else C)| = C := by
    split
    · rw [abs_neg, abs_of_nonneg c0]
    · exact abs_of_nonneg c0
  obtain ⟨f, b, h⟩ := narrow_of _ _ _ gf near (by
    rw [size]
    norm_num
    linarith)
  refine ⟨f, b, le_trans h ?_⟩
  rw [size]
  nlinarith

/-- `arith_hypot_f32` of finite floats other than 0, each at most `2 ^ 125` in size, is finite and below `2 ^ 32`. It
lies within `2 ^ -24 + 2 ^ -48` of the real length, times the length, plus `2 ^ -150`. -/
theorem hypotF32_bound (a d : Nat) (fa : binary32.finite a = true) (fd : binary32.finite d = true)
    (na : binary32.value a ≠ 0) (nd : binary32.value d ≠ 0) (ha : |(binary32.value a : ℝ)| ≤ 2 ^ 125)
    (hd : |(binary32.value d : ℝ)| ≤ 2 ^ 125) :
    binary32.finite (Functions.hypotF32 a d) = true ∧ Functions.hypotF32 a d < 2 ^ 32 ∧
      |(binary32.value (Functions.hypotF32 a d) : ℝ) -
          Real.sqrt ((binary32.value a : ℝ) ^ 2 + (binary32.value d : ℝ) ^ 2)| ≤
        (1 / 2 ^ 24 + 1 / 2 ^ 48) * Real.sqrt ((binary32.value a : ℝ) ^ 2 + (binary32.value d : ℝ) ^ 2) +
          1 / 2 ^ 150 := by
  obtain ⟨wfa, wva, -⟩ := widen_value a fa
  obtain ⟨wfd, wvd, -⟩ := widen_value d fd
  have low : (2 : ℝ) ^ (-511 : ℤ) ≤ (2 : ℝ) ^ (-149 : ℤ) := zpow_le_zpow_right₀ (by norm_num) (by norm_num)
  have high : (2 : ℝ) ^ 125 ≤ (2 : ℝ) ^ (510 : ℤ) := by
    rw [← zpow_natCast]
    exact zpow_le_zpow_right₀ (by norm_num) (by norm_num)
  obtain ⟨gf, -, near⟩ := HypotBound.hypot_bound (Functions.widen a) (Functions.widen d) wfa wfd
    (by rw [wva]; exact le_trans low ((range32 a fa).2 na)) (by rw [wva]; exact le_trans ha high)
    (by rw [wvd]; exact le_trans low ((range32 d fd).2 nd)) (by rw [wvd]; exact le_trans hd high)
  rw [wva, wvd] at near
  have s0 := Real.sqrt_nonneg ((binary32.value a : ℝ) ^ 2 + (binary32.value d : ℝ) ^ 2)
  have st : Real.sqrt ((binary32.value a : ℝ) ^ 2 + (binary32.value d : ℝ) ^ 2) ≤ 2 ^ 126 := by
    rw [Real.sqrt_le_left (by norm_num)]
    have a2 := sq_le_sq' (by linarith [neg_abs_le (binary32.value a : ℝ)]) (le_trans (le_abs_self _) ha)
    have d2 := sq_le_sq' (by linarith [neg_abs_le (binary32.value d : ℝ)]) (le_trans (le_abs_self _) hd)
    refine le_trans (add_le_add a2 d2) ?_
    norm_num
  rw [show (2 : ℝ) ^ (-49 : ℤ) = 1 / 2 ^ 49 by norm_num] at near
  unfold Functions.hypotF32
  generalize Real.sqrt ((binary32.value a : ℝ) ^ 2 + (binary32.value d : ℝ) ^ 2) = S at near s0 st ⊢
  obtain ⟨f, b, h⟩ := narrow_of _ S _ gf near (by
    rw [abs_of_nonneg s0]
    norm_num at st ⊢
    linarith)
  refine ⟨f, b, le_trans h ?_⟩
  rw [abs_of_nonneg s0]
  nlinarith

/-- A double form within `e` of a real at most 4 in size, with `e` at most 1, gives a float within the size times
`2 ^ -24`, plus `2 * e`, of it. Here `e` is at least `2 ^ -100`. -/
theorem narrow_small (g : Nat) (G e : ℝ) (fin : binary64.finite g = true) (near : |(binary64.value g : ℝ) - G| ≤ e)
    (hG : |G| ≤ 4) (e0 : 1 / 2 ^ 100 ≤ e) (e1 : e ≤ 1) :
    binary32.finite (Functions.narrow g) = true ∧ Functions.narrow g < 2 ^ 32 ∧
      |(binary32.value (Functions.narrow g) : ℝ) - G| ≤ |G| / 2 ^ 24 + 2 * e := by
  obtain ⟨f, b, h⟩ := narrow_of g G e fin near (by
    norm_num
    linarith)
  refine ⟨f, b, le_trans h ?_⟩
  have t : (1 : ℝ) / 2 ^ 150 ≤ 1 / 2 * (1 / 2 ^ 100) := by norm_num
  rw [add_div]
  have : e / 2 ^ 24 ≤ e / 2 := by
    apply div_le_div_of_nonneg_left (le_trans (by positivity) e0) (by norm_num) (by norm_num)
  linarith

/-- The bound of the double sine and cosine lies from `2 ^ -100` to 1 for an angle at most `2 ^ 40` in size. -/
theorem angle_error (A : ℝ) (hA : |A| ≤ 2 ^ 40) :
    (1 : ℝ) / 2 ^ 100 ≤ 1 / 2 ^ 43 + |A| / 2 ^ 52 ∧ (1 : ℝ) / 2 ^ 43 + |A| / 2 ^ 52 ≤ 1 := by
  have a0 := abs_nonneg A
  constructor
  · have : (1 : ℝ) / 2 ^ 100 ≤ 1 / 2 ^ 43 := by norm_num
    have : 0 ≤ |A| / 2 ^ 52 := by positivity
    linarith
  · have : |A| / 2 ^ 52 ≤ 2 ^ 40 / 2 ^ 52 := div_le_div_of_nonneg_right hA (by positivity)
    norm_num at this ⊢
    linarith

/-- `arith_sin_f32` of finite float bits of `A` with `|A| ≤ 2 ^ 40` is finite and below `2 ^ 32`. It lies within
`|sin A| / 2 ^ 24`, plus twice `2 ^ -43 + |A| / 2 ^ 52`, of `sin A`. -/
theorem sinF32_bound (a : Nat) (fa : binary32.finite a = true) (hA : |(binary32.value a : ℝ)| ≤ 2 ^ 40) :
    binary32.finite (Functions.sinF32 a) = true ∧ Functions.sinF32 a < 2 ^ 32 ∧
      |(binary32.value (Functions.sinF32 a) : ℝ) - Real.sin (binary32.value a : ℝ)| ≤
        |Real.sin (binary32.value a : ℝ)| / 2 ^ 24 + 2 * (1 / 2 ^ 43 + |(binary32.value a : ℝ)| / 2 ^ 52) := by
  obtain ⟨wf, wv, wb⟩ := widen_value a fa
  obtain ⟨gf, -, near⟩ := TrigBound.sin_bound (Functions.widen a) wb wf (by rw [wv]; exact hA)
  rw [wv] at near
  obtain ⟨e0, e1⟩ := angle_error _ hA
  exact narrow_small _ _ _ gf near (le_trans (Real.abs_sin_le_one _) (by norm_num)) e0 e1

/-- `arith_cos_f32` of finite float bits of `A` with `|A| ≤ 2 ^ 40` is finite and below `2 ^ 32`. It lies within
`|cos A| / 2 ^ 24`, plus twice `2 ^ -43 + |A| / 2 ^ 52`, of `cos A`. -/
theorem cosF32_bound (a : Nat) (fa : binary32.finite a = true) (hA : |(binary32.value a : ℝ)| ≤ 2 ^ 40) :
    binary32.finite (Functions.cosF32 a) = true ∧ Functions.cosF32 a < 2 ^ 32 ∧
      |(binary32.value (Functions.cosF32 a) : ℝ) - Real.cos (binary32.value a : ℝ)| ≤
        |Real.cos (binary32.value a : ℝ)| / 2 ^ 24 + 2 * (1 / 2 ^ 43 + |(binary32.value a : ℝ)| / 2 ^ 52) := by
  obtain ⟨wf, wv, wb⟩ := widen_value a fa
  obtain ⟨gf, -, near⟩ := TrigBound.cos_bound (Functions.widen a) wb wf (by rw [wv]; exact hA)
  rw [wv] at near
  obtain ⟨e0, e1⟩ := angle_error _ hA
  exact narrow_small _ _ _ gf near (le_trans (Real.abs_cos_le_one _) (by norm_num)) e0 e1

/-- `arith_tan_f32` of finite float bits of `A` with `|A| ≤ 2 ^ 40`, where `|cos A|` is at least four times `ε`, is
finite and below `2 ^ 32`. Here `ε` is `2 ^ -43 + |A| / 2 ^ 52`. It lies within `|tan A| / 2 ^ 24`, plus
`6 * ε / cos A ^ 2`, of `tan A`. -/
theorem tanF32_bound (a : Nat) (fa : binary32.finite a = true) (hA : |(binary32.value a : ℝ)| ≤ 2 ^ 40)
    (hc : 4 * (1 / 2 ^ 43 + |(binary32.value a : ℝ)| / 2 ^ 52) ≤ |Real.cos (binary32.value a : ℝ)|) :
    binary32.finite (Functions.tanF32 a) = true ∧ Functions.tanF32 a < 2 ^ 32 ∧
      |(binary32.value (Functions.tanF32 a) : ℝ) - Real.tan (binary32.value a : ℝ)| ≤
        |Real.tan (binary32.value a : ℝ)| / 2 ^ 24 +
          6 * (1 / 2 ^ 43 + |(binary32.value a : ℝ)| / 2 ^ 52) / Real.cos (binary32.value a : ℝ) ^ 2 := by
  obtain ⟨wf, wv, wb⟩ := widen_value a fa
  obtain ⟨gf, -, near⟩ := TrigBound.tan_bound (Functions.widen a) wb wf (by rw [wv]; exact hA)
    (by rw [wv]; exact hc)
  rw [wv] at near
  obtain ⟨-, e1⟩ := angle_error _ hA
  have e43 : (1 : ℝ) / 2 ^ 43 ≤ 1 / 2 ^ 43 + |(binary32.value a : ℝ)| / 2 ^ 52 := by
    have : 0 ≤ |(binary32.value a : ℝ)| / 2 ^ 52 := by positivity
    linarith
  have c1 := Real.abs_cos_le_one (binary32.value a : ℝ)
  have s1 := Real.abs_sin_le_one (binary32.value a : ℝ)
  have tdef : |Real.tan (binary32.value a : ℝ)| =
      |Real.sin (binary32.value a : ℝ)| / |Real.cos (binary32.value a : ℝ)| := by
    rw [Real.tan_eq_sin_div_cos, abs_div]
  unfold Functions.tanF32
  rw [← sq_abs (Real.cos (binary32.value a : ℝ))] at near ⊢
  generalize 1 / 2 ^ 43 + |(binary32.value a : ℝ)| / 2 ^ 52 = E at near hc e1 e43 ⊢
  generalize |Real.cos (binary32.value a : ℝ)| = c at near hc c1 tdef ⊢
  have clo : (1 : ℝ) / 2 ^ 41 ≤ c := by
    refine le_trans ?_ hc
    norm_num at e43 ⊢
    linarith
  have cpos : 0 < c := lt_of_lt_of_le (by positivity) clo
  have tan_top : |Real.tan (binary32.value a : ℝ)| ≤ 2 ^ 41 := by
    rw [tdef, div_le_iff₀ cpos]
    have : (2 : ℝ) ^ 41 * (1 / 2 ^ 41) ≤ 2 ^ 41 * c := mul_le_mul_of_nonneg_left clo (by positivity)
    rw [mul_one_div_cancel (by positivity)] at this
    linarith
  have c2 : c ^ 2 ≤ 1 := by nlinarith
  have c2lo : (1 : ℝ) / 2 ^ 82 ≤ c ^ 2 := by
    have := pow_le_pow_left₀ (by positivity) clo 2
    refine le_trans (le_of_eq ?_) this
    norm_num
  have c2pos : 0 < c ^ 2 := by positivity
  have W0 : (1 : ℝ) / 2 ^ 43 ≤ E / c ^ 2 := by
    rw [le_div_iff₀ c2pos]
    nlinarith
  have W1 : E / c ^ 2 ≤ 2 ^ 82 := by
    rw [div_le_iff₀ c2pos]
    have : (2 : ℝ) ^ 82 * (1 / 2 ^ 82) ≤ 2 ^ 82 * c ^ 2 := mul_le_mul_of_nonneg_left c2lo (by positivity)
    rw [mul_one_div_cancel (by positivity)] at this
    linarith
  rw [mul_div_assoc] at near ⊢
  generalize E / c ^ 2 = W at near W0 W1 ⊢
  obtain ⟨f, b, h⟩ := narrow_of _ _ _ gf near (by
    norm_num at tan_top W1 ⊢
    linarith)
  refine ⟨f, b, le_trans h ?_⟩
  have t : (1 : ℝ) / 2 ^ 150 ≤ 1 / 2 * (1 / 2 ^ 43) := by norm_num
  rw [add_div]
  have : 5 * W / 2 ^ 24 ≤ W / 2 := by
    rw [div_le_div_iff₀ (by positivity) (by positivity)]
    nlinarith
  linarith

/-- The exponential of a real at most 88, times 1.02, is at most `2 ^ 127`. -/
theorem exp_top (x : ℝ) (hi : x ≤ 88) : Real.exp x * (102 / 100) ≤ (2 : ℝ) ^ (127 : ℤ) := by
  have l2 := Real.log_two_gt_d9
  have a : (102 : ℝ) / 100 ≤ Real.exp (2 / 100) := by
    have := Real.add_one_le_exp ((2 : ℝ) / 100)
    linarith
  have b : Real.exp x * Real.exp (2 / 100) ≤ Real.exp (127 * Real.log 2) := by
    rw [← Real.exp_add]
    exact Real.exp_le_exp.mpr (by linarith)
  have c : Real.exp (127 * Real.log 2) = (2 : ℝ) ^ (127 : ℤ) := by
    rw [mul_comm, Real.exp_mul, Real.exp_log (by norm_num)]
    exact_mod_cast Real.rpow_natCast 2 127
  rw [← c]
  exact le_trans (mul_le_mul_of_nonneg_left a (Real.exp_pos x).le) b

/-- `arith_exp_f32` of finite float bits of a power `P` from -708 to 88 is finite and below `2 ^ 32`. It lies within
`2 ^ -24 + 2 ^ -48` of `exp P`, times `exp P`, plus `2 ^ -150`. -/
theorem expF32_bound (p : Nat) (fp : binary32.finite p = true) (lo : (-708 : ℝ) ≤ (binary32.value p : ℝ))
    (hi : (binary32.value p : ℝ) ≤ 88) :
    binary32.finite (Functions.expF32 p) = true ∧ Functions.expF32 p < 2 ^ 32 ∧
      |(binary32.value (Functions.expF32 p) : ℝ) - Real.exp (binary32.value p : ℝ)| ≤
        (1 / 2 ^ 24 + 1 / 2 ^ 48) * Real.exp (binary32.value p : ℝ) + 1 / 2 ^ 150 := by
  obtain ⟨wf, wv, -⟩ := widen_value p fp
  obtain ⟨gf, -, near⟩ := ExpBound.exp_bound (Functions.widen p) wf (by rw [wv]; exact lo)
    (by rw [wv]; linarith)
  rw [wv, show (2 : ℝ) ^ (-49 : ℤ) = 1 / 2 ^ 49 by norm_num] at near
  have top := exp_top _ hi
  have e0 := Real.exp_pos (binary32.value p : ℝ)
  unfold Functions.expF32
  generalize Real.exp (binary32.value p : ℝ) = S at near top e0 ⊢
  obtain ⟨f, b, h⟩ := narrow_of _ S _ gf near (by
    rw [abs_of_pos e0]
    refine le_trans ?_ top
    nlinarith)
  refine ⟨f, b, le_trans h ?_⟩
  rw [abs_of_pos e0]
  nlinarith

/-- The logarithm of a finite float above 0 is at most 149 times `log 2` in size. -/
theorem log_range (v : Nat) (fv : binary32.finite v = true) (pos : 0 < binary32.value v) :
    |Real.log (binary32.value v : ℝ)| ≤ 149 * Real.log 2 := by
  obtain ⟨top, low⟩ := range32 v fv
  have p : (0 : ℝ) < (binary32.value v : ℝ) := by exact_mod_cast pos
  have l := low (ne_of_gt pos)
  rw [abs_of_pos p] at top l
  have l2 := Real.log_pos (show (1 : ℝ) < 2 by norm_num)
  have a := Real.log_le_log p top
  have b := Real.log_le_log (by positivity) l
  rw [Real.log_zpow] at a b
  push_cast at a b
  rw [abs_le]
  constructor <;> linarith

/-- `arith_log_f32` of finite float bits of a value `V` above 0 is finite and below `2 ^ 32`. It lies within
`2 ^ -24 + 2 ^ -47` of `log V`, times its size, plus `2 ^ -150`. -/
theorem logF32_bound (v : Nat) (fv : binary32.finite v = true) (pos : 0 < binary32.value v) :
    binary32.finite (Functions.logF32 v) = true ∧ Functions.logF32 v < 2 ^ 32 ∧
      |(binary32.value (Functions.logF32 v) : ℝ) - Real.log (binary32.value v : ℝ)| ≤
        (1 / 2 ^ 24 + 1 / 2 ^ 47) * |Real.log (binary32.value v : ℝ)| + 1 / 2 ^ 150 := by
  obtain ⟨wf, wv, wb⟩ := widen_value v fv
  obtain ⟨gf, -, near, -⟩ := LogBound.log_bound (Functions.widen v) wb wf (by rw [wv]; exact pos)
  rw [wv, show (2 : ℝ) ^ (-48 : ℤ) = 1 / 2 ^ 48 by norm_num] at near
  have size := log_range v fv pos
  have l2 := Real.log_two_lt_d9
  have L0 := abs_nonneg (Real.log (binary32.value v : ℝ))
  unfold Functions.logF32
  obtain ⟨f, b, h⟩ := narrow_of _ _ _ gf near (by
    generalize |Real.log (binary32.value v : ℝ)| = L at size L0 ⊢
    norm_num
    linarith)
  refine ⟨f, b, le_trans h ?_⟩
  generalize |Real.log (binary32.value v : ℝ)| = L at L0 ⊢
  nlinarith

/-- `arith_log2_f32` of finite float bits of a value `V` above 0 is finite and below `2 ^ 32`. It lies within
`2 ^ -24 + 2 ^ -46` of `log V / log 2`, times its size, plus `2 ^ -46`. -/
theorem log2F32_bound (v : Nat) (fv : binary32.finite v = true) (pos : 0 < binary32.value v) :
    binary32.finite (Functions.log2F32 v) = true ∧ Functions.log2F32 v < 2 ^ 32 ∧
      |(binary32.value (Functions.log2F32 v) : ℝ) - Real.log (binary32.value v : ℝ) / Real.log 2| ≤
        (1 / 2 ^ 24 + 1 / 2 ^ 46) * |Real.log (binary32.value v : ℝ) / Real.log 2| + 1 / 2 ^ 46 := by
  obtain ⟨wf, wv, wb⟩ := widen_value v fv
  obtain ⟨gf, -, near, -⟩ := LogFamily.log2_bound (Functions.widen v) wb wf (by rw [wv]; exact pos)
  rw [wv] at near
  have l2 := Real.log_pos (show (1 : ℝ) < 2 by norm_num)
  have size : |Real.log (binary32.value v : ℝ) / Real.log 2| ≤ 149 := by
    rw [abs_div, abs_of_pos l2, div_le_iff₀ l2]
    exact log_range v fv pos
  have L0 := abs_nonneg (Real.log (binary32.value v : ℝ) / Real.log 2)
  unfold Functions.log2F32
  obtain ⟨f, b, h⟩ := narrow_of _ _ _ gf near (by
    generalize |Real.log (binary32.value v : ℝ) / Real.log 2| = L at size L0 ⊢
    norm_num
    linarith)
  refine ⟨f, b, le_trans h ?_⟩
  generalize |Real.log (binary32.value v : ℝ) / Real.log 2| = L at L0 ⊢
  nlinarith

/-- `arith_pow_f32` of finite floats, a base `B` above 0 and a power `P`, is finite and below `2 ^ 32`, where
`P * log B` lies from -707 to 88. It lies within `2 ^ -24 + 2 ^ -47`, plus `2 ^ -45` times the size of `P * log B`, of
`B ^ P`, times `B ^ P`, plus `2 ^ -150`. -/
theorem powF32_bound (b p : Nat) (fb : binary32.finite b = true) (fp : binary32.finite p = true)
    (pos : 0 < binary32.value b)
    (lo : (-707 : ℝ) ≤ (binary32.value p : ℝ) * Real.log (binary32.value b : ℝ))
    (hi : (binary32.value p : ℝ) * Real.log (binary32.value b : ℝ) ≤ 88) :
    binary32.finite (Functions.powF32 b p) = true ∧ Functions.powF32 b p < 2 ^ 32 ∧
      |(binary32.value (Functions.powF32 b p) : ℝ) - (binary32.value b : ℝ) ^ (binary32.value p : ℝ)| ≤
        (1 / 2 ^ 24 + 1 / 2 ^ 47 + 1 / 2 ^ 45 * |(binary32.value p : ℝ) * Real.log (binary32.value b : ℝ)|) *
          (binary32.value b : ℝ) ^ (binary32.value p : ℝ) + 1 / 2 ^ 150 := by
  obtain ⟨wfb, wvb, wbb⟩ := widen_value b fb
  obtain ⟨wfp, wvp, -⟩ := widen_value p fp
  obtain ⟨gf, -, near⟩ := PowBound.pow_bound (Functions.widen b) (Functions.widen p) wbb wfb wfp
    (by rw [wvb]; exact pos) (by rw [wvb, wvp]; exact lo) (by rw [wvb, wvp]; linarith)
  rw [wvb, wvp] at near
  have bpos : (0 : ℝ) < (binary32.value b : ℝ) := by exact_mod_cast pos
  have asExp : (binary32.value b : ℝ) ^ (binary32.value p : ℝ) =
      Real.exp ((binary32.value p : ℝ) * Real.log (binary32.value b : ℝ)) := by
    rw [Real.rpow_def_of_pos bpos, mul_comm]
  have top := exp_top _ hi
  rw [← asExp] at top
  have S0 : (0 : ℝ) < (binary32.value b : ℝ) ^ (binary32.value p : ℝ) := Real.rpow_pos_of_pos bpos _
  have X1 : |(binary32.value p : ℝ) * Real.log (binary32.value b : ℝ)| ≤ 707 := by
    rw [abs_le]
    constructor <;> linarith
  have X0 := abs_nonneg ((binary32.value p : ℝ) * Real.log (binary32.value b : ℝ))
  unfold Functions.powF32
  generalize (binary32.value b : ℝ) ^ (binary32.value p : ℝ) = S at near top S0 ⊢
  generalize |(binary32.value p : ℝ) * Real.log (binary32.value b : ℝ)| = X at near X0 X1 ⊢
  have XS : X * S ≤ 707 * S := mul_le_mul_of_nonneg_right X1 S0.le
  have XS0 : 0 ≤ X * S := mul_nonneg X0 S0.le
  obtain ⟨f, b, h⟩ := narrow_of _ S _ gf near (by
    rw [abs_of_pos S0]
    refine le_trans ?_ top
    have e : S + (1 / 2 ^ 48 + 1 / 2 ^ 46 * X) * S = S + 1 / 2 ^ 48 * S + 1 / 2 ^ 46 * (X * S) := by ring
    rw [e]
    norm_num
    linarith)
  refine ⟨f, b, le_trans h ?_⟩
  rw [abs_of_pos S0]
  have e1 : (1 / 2 ^ 48 + 1 / 2 ^ 46 * X) * S = 1 / 2 ^ 48 * S + 1 / 2 ^ 46 * (X * S) := by ring
  have e2 : (1 / 2 ^ 24 + 1 / 2 ^ 47 + 1 / 2 ^ 45 * X) * S =
      1 / 2 ^ 24 * S + 1 / 2 ^ 47 * S + 1 / 2 ^ 45 * (X * S) := by ring
  rw [e1, e2]
  generalize X * S = Y at XS0 ⊢
  norm_num
  linarith

/-- `arith_atan_f32` of finite float bits of `R` is finite and below `2 ^ 32`. It lies within
`|arctan R| / 2 ^ 24 + 2 ^ -39` of `arctan R`. -/
theorem atanF32_bound (r : Nat) (fr : binary32.finite r = true) :
    binary32.finite (Functions.atanF32 r) = true ∧ Functions.atanF32 r < 2 ^ 32 ∧
      |(binary32.value (Functions.atanF32 r) : ℝ) - Real.arctan (binary32.value r : ℝ)| ≤
        |Real.arctan (binary32.value r : ℝ)| / 2 ^ 24 + 2 * (1 / 2 ^ 40) := by
  obtain ⟨wf, wv, wb⟩ := widen_value r fr
  obtain ⟨gf, -, near⟩ := AtanBound.atan_bound (Functions.widen r) wb wf
  rw [wv] at near
  have size : |Real.arctan (binary32.value r : ℝ)| ≤ 4 := by
    have a := Real.arctan_lt_pi_div_two (binary32.value r : ℝ)
    have b := Real.neg_pi_div_two_lt_arctan (binary32.value r : ℝ)
    have p := Real.pi_le_four
    rw [abs_le]
    constructor <;> linarith
  exact narrow_small _ _ _ gf near size (by norm_num) (by norm_num)

/-- `arith_asin_f32` of finite float bits of `S` is finite and below `2 ^ 32`. It lies within
`|arcsin S| / 2 ^ 24 + 2 ^ -38` of `arcsin S`. -/
theorem asinF32_bound (s : Nat) (fs : binary32.finite s = true) :
    binary32.finite (Functions.asinF32 s) = true ∧ Functions.asinF32 s < 2 ^ 32 ∧
      |(binary32.value (Functions.asinF32 s) : ℝ) - Real.arcsin (binary32.value s : ℝ)| ≤
        |Real.arcsin (binary32.value s : ℝ)| / 2 ^ 24 + 2 * (1 / 2 ^ 39) := by
  obtain ⟨wf, wv, wb⟩ := widen_value s fs
  obtain ⟨gf, -, near⟩ := ArcBound.asin_bound (Functions.widen s) wb wf
  rw [wv] at near
  have size : |Real.arcsin (binary32.value s : ℝ)| ≤ 4 := by
    have a := Real.arcsin_le_pi_div_two (binary32.value s : ℝ)
    have b := Real.neg_pi_div_two_le_arcsin (binary32.value s : ℝ)
    have p := Real.pi_le_four
    rw [abs_le]
    constructor <;> linarith
  exact narrow_small _ _ _ gf near size (by norm_num) (by norm_num)

/-- `arith_acos_f32` of finite float bits of `C` is finite and below `2 ^ 32`. It lies within
`|arccos C| / 2 ^ 24 + 2 ^ -37` of `arccos C`. -/
theorem acosF32_bound (c : Nat) (fc : binary32.finite c = true) :
    binary32.finite (Functions.acosF32 c) = true ∧ Functions.acosF32 c < 2 ^ 32 ∧
      |(binary32.value (Functions.acosF32 c) : ℝ) - Real.arccos (binary32.value c : ℝ)| ≤
        |Real.arccos (binary32.value c : ℝ)| / 2 ^ 24 + 2 * (1 / 2 ^ 38) := by
  obtain ⟨wf, wv, wb⟩ := widen_value c fc
  obtain ⟨gf, -, near⟩ := ArcBound.acos_bound (Functions.widen c) wb wf
  rw [wv] at near
  have size : |Real.arccos (binary32.value c : ℝ)| ≤ 4 := by
    have a := Real.arccos_le_pi (binary32.value c : ℝ)
    have b := Real.arccos_nonneg (binary32.value c : ℝ)
    have p := Real.pi_le_four
    rw [abs_le]
    constructor <;> linarith
  exact narrow_small _ _ _ gf near size (by norm_num) (by norm_num)

/-- `arith_atan2_f32` of finite float bits of `D` and `A` is finite and below `2 ^ 32`. It lies within the size of the
argument of `A + D i` times `2 ^ -24`, plus `2 ^ -38`, of that argument. -/
theorem atan2F32_bound (d a : Nat) (fd : binary32.finite d = true) (fa : binary32.finite a = true) :
    binary32.finite (Functions.atan2F32 d a) = true ∧ Functions.atan2F32 d a < 2 ^ 32 ∧
      |(binary32.value (Functions.atan2F32 d a) : ℝ) -
          Complex.arg ⟨(binary32.value a : ℝ), (binary32.value d : ℝ)⟩| ≤
        |Complex.arg ⟨(binary32.value a : ℝ), (binary32.value d : ℝ)⟩| / 2 ^ 24 + 2 * (1 / 2 ^ 39) := by
  obtain ⟨wfd, wvd, -⟩ := widen_value d fd
  obtain ⟨wfa, wva, -⟩ := widen_value a fa
  have quotient : |(binary32.value d : ℝ) / (binary32.value a : ℝ)| ≤ (2 : ℝ) ^ (1023 : ℤ) := by
    by_cases za : binary32.value a = 0
    · rw [za, Rat.cast_zero, div_zero, abs_zero]
      positivity
    · have low := (range32 a fa).2 za
      have top := (range32 d fd).1
      have p : (0 : ℝ) < |(binary32.value a : ℝ)| := lt_of_lt_of_le (by positivity) low
      rw [abs_div, div_le_iff₀ p]
      calc |(binary32.value d : ℝ)| ≤ (2 : ℝ) ^ (128 : ℤ) := top
        _ ≤ (2 : ℝ) ^ (1023 + -149 : ℤ) := zpow_le_zpow_right₀ (by norm_num) (by norm_num)
        _ = (2 : ℝ) ^ (1023 : ℤ) * (2 : ℝ) ^ (-149 : ℤ) := zpow_add₀ (by norm_num) _ _
        _ ≤ (2 : ℝ) ^ (1023 : ℤ) * |(binary32.value a : ℝ)| := mul_le_mul_of_nonneg_left low (by positivity)
  obtain ⟨gf, -, near⟩ := ArcBound.atan2_bound (Functions.widen d) (Functions.widen a) wfd wfa
    (by rw [wvd, wva]; exact quotient)
  rw [wvd, wva] at near
  exact narrow_small _ _ _ gf near (le_trans (Complex.abs_arg_le_pi _) Real.pi_le_four) (by norm_num) (by norm_num)

end Arith.NarrowBound
