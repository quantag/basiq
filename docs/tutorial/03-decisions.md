<!-- learn: bq-decisions -->
# Decisions with IF

> A program becomes interesting when it does different things in different situations. IF ... THEN ... ELSE is how it decides.

## IF ... THEN

```baq
10 INPUT "What is the temperature outside"; T
20 IF T < 0 THEN PRINT "It is freezing. Take gloves."
30 IF T >= 25 THEN PRINT "Summer! Take water."
40 PRINT "Have a nice day."
```

After `IF` comes a **condition**, something that is either true or false. When it is true, the statements after `THEN` run. When it is false, the program goes on with the next line. Line 40 runs either way.

The comparisons are:

| Write | Means |
|---|---|
| `=` | equal |
| `<>` | not equal |
| `<` and `>` | less than, greater than |
| `<=` and `>=` | less or equal, greater or equal |

## ELSE: one or the other

```baq
10 INPUT "Give me a whole number"; N
20 IF N MOD 2 = 0 THEN PRINT N; " is even" ELSE PRINT N; " is odd"
```

With `ELSE`, exactly one of the two parts runs. The whole IF, with THEN and ELSE, is written on one line.

## Several statements after THEN

A colon `:` puts several statements on one line. After THEN they all run, or none of them:

```baq
10 INPUT "Password (a number)"; P
20 IF P = 1234 THEN PRINT "Welcome!" : PRINT "You have 3 new messages." ELSE PRINT "Wrong password."
```

## AND, OR, NOT

Conditions can be combined. `AND` is true when both parts are true, `OR` when at least one is, and `NOT` turns true into false and back.

```baq
10 INPUT "Your age"; AGE
20 IF AGE >= 13 AND AGE <= 19 THEN PRINT "You are a teenager."
30 IF AGE < 6 OR AGE >= 65 THEN PRINT "Free entry to the museum."
40 IF NOT (AGE = 18) THEN PRINT "Not eighteen."
```

## A secret: true is 1

For the computer, a condition is a number: 1 for true and 0 for false. You can print it:

```baq
10 PRINT 5 > 3
20 PRINT 5 < 3
```

This will be useful later, when measured qubits give 0 and 1.

## Your turn

Write a program that asks for a test score from 0 to 100 and prints "passed" when it is 50 or more, and "try again" otherwise. Then add: when the score is 90 or more, it also prints "excellent".

<details><summary>One solution</summary>

```baq
10 INPUT "Score"; S
20 IF S >= 50 THEN PRINT "passed" ELSE PRINT "try again"
30 IF S >= 90 THEN PRINT "excellent"
```

</details>

## Questions

<!-- quiz bq3-1 choice 1 -->

**Question.** N is 7. Which line prints something?

1. `IF N > 7 THEN PRINT "yes"`
2. `IF N >= 7 THEN PRINT "yes"`
3. `IF N <> 7 THEN PRINT "yes"`

<details><summary>Answer</summary>

**2.** 7 is not greater than 7, but it is greater than or equal to 7. `<>` means "not equal", which is false for 7.

</details>

<!-- quiz bq3-2 number 0 0 -->

**Question.** What does `PRINT 2 > 3 OR 1 > 2` print?

<details><summary>Answer</summary>

**0.** Both comparisons are false, so OR is false too, and false is printed as 0.

</details>

<!-- quiz bq3-3 choice 2 -->

**Question.** A is 1 and B is 0. Which condition is true?

1. `A = 1 AND B = 1`
2. `A = 0 OR B = 1`
3. `A = 1 AND NOT (B = 1)`

<details><summary>Answer</summary>

**3.** A = 1 is true and B = 1 is false, so NOT (B = 1) is true, and true AND true is true.

</details>
