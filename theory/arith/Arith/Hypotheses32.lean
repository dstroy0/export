import Arith.Hypotheses
import Arith.NarrowBound

/-!
# arith, the tests of the hypotheses of the float forms

Each theorem of `Near32.lean` and `NarrowBound.lean` holds under its hypotheses. This file gives witnesses: values
where all the hypotheses of a theorem hold at the same time. So no theorem holds only because no value meets its
hypotheses. The witnesses are the float bits of 0 and of 1.
-/

namespace Arith.Hypotheses32

open Arith Arith.Exact Arith.Floor Arith.Functions Arith.Hypotheses

/-- The value of the float bits of 0 is 0, and the bits are finite. -/
theorem zero32_facts : binary32.finite 0 = true ∧ binary32.value 0 = 0 := by
  refine ⟨by decide, ?_⟩
  rw [F32.value32, show binary32.significand 0 = 0 by decide]
  simp

/-- The greatest finite float is at least 1. -/
theorem one_le_greatest32 : (1 : Rat) ≤ Near32.greatest := by
  refine Rat.le_trans ?_ Near32.pow127_le
  rw [← pow2_zero]
  exact pow2_le_pow2 (by decide)

/-- The rational 1 meets the hypotheses of `roundMagnitude_near`, `quantum_le`, `quantum_pow`, `round_near` and
`near_abs` of `Near32`. -/
theorem near32_witness : (0 : Rat) < 1 ∧ (1 : Rat) ≠ 0 ∧ (1 : Rat) ≤ Near32.greatest ∧
    Near.magnitude 1 ≤ Near32.greatest := by
  refine ⟨by decide, by decide, one_le_greatest32, ?_⟩
  rw [magnitude_one]
  exact one_le_greatest32

/-- The double bits of 1, with `G = 1`, meet the hypotheses of `narrow_near`, of `narrow_of` with `d = 0`, and of
`narrow_small` with `e = 2 ^ -100`. The real 1 meets those of `big_ok` and `cube_top`. -/
theorem narrow_near_witness :
    binary64.finite one = true ∧ Near.magnitude (binary64.value one) ≤ Near32.greatest ∧
      |(binary64.value one : ℝ) - 1| ≤ 0 ∧ |(1 : ℝ)| + 0 ≤ (2 : ℝ) ^ (127 : ℤ) ∧
      |(binary64.value one : ℝ) - 1| ≤ 1 / 2 ^ 100 ∧ |(1 : ℝ)| ≤ 4 ∧ (1 : ℝ) / 2 ^ 100 ≤ 1 ∧
      (0 : ℝ) ≤ 1 ∧ (1 : ℝ) ≤ (2 : ℝ) ^ (128 : ℤ) := by
  obtain ⟨f, -, v, -⟩ := one_facts
  rw [v]
  refine ⟨f, near32_witness.2.2.2, ?_⟩
  norm_num

/-- The float bits of 1 meet the hypotheses of `range32`, `rootF32_bound`, `cbrtF32_bound`, `hypotF32_bound`,
`expF32_bound`, `log_range`, `logF32_bound`, `log2F32_bound`, `atanF32_bound`, `asinF32_bound`, `acosF32_bound` and
`atan2F32_bound`. As the base and as the power, they meet those of `powF32_bound`. The real 1 meets that of
`exp_top`. -/
theorem forms32_witness :
    binary32.finite one32 = true ∧ 0 < binary32.value one32 ∧ binary32.value one32 ≠ 0 ∧
      |(binary32.value one32 : ℝ)| ≤ 2 ^ 125 ∧ (-708 : ℝ) ≤ (binary32.value one32 : ℝ) ∧
      (binary32.value one32 : ℝ) ≤ 88 ∧
      (-707 : ℝ) ≤ (binary32.value one32 : ℝ) * Real.log (binary32.value one32 : ℝ) ∧
      (binary32.value one32 : ℝ) * Real.log (binary32.value one32 : ℝ) ≤ 88 := by
  rw [one32_value]
  refine ⟨by decide, by decide, by decide, ?_⟩
  rw [Rat.cast_one, Real.log_one]
  norm_num

/-- The float bits of 0 meet the hypotheses of `angle_error`, `sinF32_bound`, `cosF32_bound` and `tanF32_bound`. -/
theorem angle32_witness :
    binary32.finite 0 = true ∧ |(binary32.value 0 : ℝ)| ≤ 2 ^ 40 ∧
      4 * (1 / 2 ^ 43 + |(binary32.value 0 : ℝ)| / 2 ^ 52) ≤ |Real.cos (binary32.value 0 : ℝ)| := by
  obtain ⟨f, v⟩ := zero32_facts
  rw [v]
  refine ⟨f, by norm_num, ?_⟩
  rw [Rat.cast_zero, Real.cos_zero]
  norm_num

end Arith.Hypotheses32
