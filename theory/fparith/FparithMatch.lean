import Fparith

/-!
# The lines of fparith_values.c, from the Lean model

Each line has the name of the function, the round and the number, in the order and the form of
`utils/test/includes/base/fparith/prove/fparith_values.c`. The inputs come from the same splitmix64 state.
`harness.py fparith match` compares the two outputs line by line.
-/

open Fparith

/-- The rounds, each a set of inputs, and the words of one round. -/
def rounds : Nat := 4000
def words : Nat := 12

/-- splitmix64: the next state, and the word. -/
def nextWord (state : UInt64) : UInt64 × Nat :=
  let s := state + 0x9E3779B97F4A7C15
  let a := (s ^^^ (s >>> 30)) * 0xBF58476D1CE4E5B9
  let b := (a ^^^ (a >>> 27)) * 0x94D049BB133111EB
  (s, (b ^^^ (b >>> 31)).toNat)

/-- A form from a word: 2 to 64 bits, with one whole bit at least. -/
def formOf (w : Nat) : Form :=
  let bits := 2 + w % 63
  let whole := 1 + (w / 64) % bits
  ⟨whole, bits - whole⟩

/-- A number of the form from a word. One round of four takes an end of the form or a number beside 0. -/
def numberOf (w pick : Nat) (f : Form) : Int :=
  let p : Int := (2 ^ (f.whole + f.part - 1) : Nat)
  match pick % 16 with
  | 0 => -p
  | 1 => p - 1
  | 2 => 0
  | 3 => -1
  | _ => wrapped (w : Int) (f.whole + f.part)

def styleOf (n : Nat) : Style :=
  match n with
  | 0 => .nearest
  | 1 => .down
  | 2 => .zero
  | 3 => .up
  | _ => .halfUp

def size (n : Int) : Int := n.natAbs

def main : IO Unit := do
  let out ← IO.getStdout
  let mut state : UInt64 := 0x0123456789ABCDEF
  for round in [0:rounds] do
    let mut word : Array Nat := #[]
    for _ in [0:words] do
      let (s, next) := nextWord state
      state := s
      word := word.push next
    let line := fun (name : String) (n : Int) => out.putStr s!"{name} {round} {n}\n"
    let at_ := fun (i : Nat) => word[i]!
    let style := styleOf (at_ 5 / 256 % 5)
    let wraps := at_ 5 / 2048 % 2 == 1
    let fx := formOf (at_ 0)
    let fy := formOf (at_ 1)
    let to := formOf (at_ 2)
    let x := numberOf (at_ 3) (at_ 5) fx
    let y := numberOf (at_ 4) (at_ 5 / 16) fy
    line "resized" (fresized x fx to style wraps)
    line "sum" (fsum x y fx fy to style wraps)
    line "difference" (fdifference x y fx fy to style wraps)
    line "product" (fproduct x y fx fy to style wraps)
    line "quotient" (fquotient x y fx fy to style wraps)
    line "root" (froot x.natAbs fx.part to style wraps)
    line "root_quarters" (rootQuarters x)
    let one : Form := ⟨16 - at_ 0 % 15, 16 + at_ 0 % 15⟩
    let other : Form := ⟨16 - at_ 1 % 15, 16 + at_ 1 % 15⟩
    let result : Form := ⟨16 - at_ 2 % 15, 16 + at_ 2 % 15⟩
    line "narrow" (fnarrowProduct (numberOf (at_ 3) (at_ 5) one) (numberOf (at_ 4) (at_ 5 / 16) other)
      (one.part + other.part - result.part) result)
    let z := numberOf (at_ 6) (at_ 9) (formOf (at_ 10))
    let w := numberOf (at_ 7) (at_ 9 / 16) (formOf (at_ 11))
    let under := numberOf (at_ 8) (at_ 9 / 256) (formOf (at_ 2))
    let shift := at_ 9 / 4096 % 64
    line "scaled" (scaled x y shift style wraps)
    line "dot" (exactShifted (dotExact x y z w) shift style wraps)
    line "cross" (exactShifted (crossExact x y z w) shift style wraps)
    line "dot_over" (exactDivided (dotExact x y z w) under style wraps)
    line "cross_over" (exactDivided (crossExact x y z w) under style wraps)
    line "ratio" (exactDivided (exactProduct x y) under style wraps)
    line "inverse" (exactDivided (power (at_ 9 / 262144 % 127)) under style wraps)
    line "order" (order x y z w)
    line "order_swapped" (order x y y x)
    line "between" (if between x y z w under x then 1 else 0)
    let a := x.tdiv 4
    let b := y.tdiv 4
    let c := z.tdiv 4
    line "dot_three" (exactShifted (dotThreeExact a b c (w.tdiv 4) (under.tdiv 4) (x.tdiv 4)) shift style wraps)
    line "length" (flength a b)
    line "length_three" (flengthThree a b c)
    let way := funit a b style wraps
    line "unit" way.length
    line "unit_x" way.x
    line "unit_y" way.y
    let foot := triangle (size a) (size b) (size c) style wraps
    line "foot" foot.1
    line "height" foot.2
    let part := if fx.part > to.part then fx.part else to.part
    line "brought" (brought x part to style wraps)
    line "unwound" (unwound a b (size c / 8 + 1))
