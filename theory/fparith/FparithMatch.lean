import Fparith

/-!
# The lines of fparith_values.c, from the Lean model

Each line has the name of the function, the round and the number, in the order and the form of
`utils/test/includes/base/fparith/prove/fparith_values.c`. The inputs come from the same splitmix64 state.
`harness.py fparith match` compares the two outputs line by line.
-/

open Fparith

/-- The rounds, each a set of inputs. -/
def rounds : Nat := 4000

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

def line (name : String) (round : Nat) (n : Int) : String := s!"{name} {round} {n}"

def main : IO Unit := do
  let mut state : UInt64 := 0x0123456789ABCDEF
  for round in [0:rounds] do
    let (s, a) := nextWord state
    let (s, b) := nextWord s
    let (s, c) := nextWord s
    let (s, w) := nextWord s
    let (s, v) := nextWord s
    let (s, pick) := nextWord s
    state := s
    let fx := formOf a
    let fy := formOf b
    let to := formOf c
    let x := numberOf w pick fx
    let y := numberOf v (pick / 16) fy
    let truncates := pick / 256 % 2 == 1
    let wraps := pick / 512 % 2 == 1
    IO.println (line "resized" round (fresized x fx to truncates wraps))
    IO.println (line "sum" round (fsum x y fx fy to truncates wraps))
    IO.println (line "difference" round (fdifference x y fx fy to truncates wraps))
    IO.println (line "product" round (fproduct x y fx fy to truncates wraps))
    IO.println (line "quotient" round (fquotient x y fx fy to truncates wraps))
    -- the narrow product takes two numbers of 32 bits, in forms from 16.16 to 2.30
    let one : Form := ⟨16 - a % 15, 16 + a % 15⟩
    let other : Form := ⟨16 - b % 15, 16 + b % 15⟩
    let result : Form := ⟨16 - c % 15, 16 + c % 15⟩
    let x := numberOf w pick one
    let y := numberOf v (pick / 16) other
    IO.println (line "narrow" round (fnarrowProduct x y (one.part + other.part - result.part) result))
