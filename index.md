---
title: "Professional Self-Assessment"
---

{% include nav.html %}

# Professional Self-Assessment

Chris Helm  
Southern New Hampshire University  
CSS499 Computer Science Capstone  
Ramsey Kraya  
December 11, 2026

**Word version:** [Download (.docx)](Word_Documents/Helm%20Christopher%20Professional%20Self-Assessment.docx)

## Introduction

I am a computer science student at Southern New Hampshire University, and I am looking for a position as a systems engineer or an algorithm engineer. I am available to start immediately.

Four values guide how I work: maintainability, functionality, efficiency and adaptability. The code has to do its job, someone else has to be able to change it, it has to run efficiently, and I choose the technique that fits the problem instead of forcing every problem into one paradigm. The capstone is where I applied those values, so it is my main example throughout this self-assessment.

## Outcomes

### Collaboration

I worked as an intern at Live In the Game Studio, LLC for a few years. My role was AI programmer and game systems programmer, and that studio work is where my team experience comes from. The capstone is where I practiced the part of teamwork that shows up in a code repository: writing code that another person can review, understand and change.

The capstone started with a code review video of my original CS 300 program, which I used to identify its problems and plan the enhancements.

I already write comments for a reader who has not seen the code, and I applied that standard to this project, including the original program.

### Communication

At UAT I practiced communicating with stakeholders extensively, in three of my classes. I also talk about my field with colleagues and acquaintances on a regular basis, and I have to use plain language and metaphors to explain concepts to them.

In the capstone I wrote for three different audiences: peers or a manager in the code review, an instructor in the narratives, and the person at the console in the error messages. My narratives report limits as well as results, so a reader deciding whether to use a design has the whole picture.

### Data Structures and Algorithms

In the capstone I designed my own sorting algorithm, PartitionSort, which assigns each object to a partition, keeps each partition in a self-balancing tree, and reads the trees back in order. Its cost is O(n + k + Σ nⱼ log nⱼ), where k is the number of partitions and nⱼ is the number of objects in partition j. That approaches O(n + k) when objects spread well across partitions and is O(n log n) when they all land in one. I also identified the cost of the original program's approach, sorting the whole list again after every insert, as O(n² log n), and replaced it with sorting once. Big-O leaves out constants and lower-order terms, so an algorithm with the better bound can still lose in practice, which is why I measure as well as analyze. The Enhancement Two narrative has the details.

### Software Engineering and Databases

I design programs in layers with defined responsibilities, and I put the parts most likely to change behind an interface. I run the same contract tests against every implementation of an interface, so a replacement has to behave the same as what it replaces. The Enhancement One narrative has the details.

In databases, I let the database enforce its own rules with constraints and keys, load data in a single transaction that rolls back on failure, use prepared statements with bound parameters, and check how queries run with the query plan. The Enhancement Three narrative has the details.

### Security

I treat every outside input, whether a file or a console, as untrusted and validate it explicitly before it is stored. I design operations so that a failure changes nothing, and I use parameterized queries so that data is never executed as code. The Enhancement One and Enhancement Three narratives have the details.

## Artifact Overview

I used one artifact for all three categories: the ABCU course advising program from CS 300, a C++ console program that loads a course catalog from a CSV file, keeps it sorted, and lets the user list courses or look one up with its prerequisites. The three enhancements build on each other, and each depends on the interface the one before it created.

- Enhancement One (software design and engineering) split the program into layers and defined the CourseRepository interface that storage sits behind.
- Enhancement Two (algorithms and data structures) replaced what sits behind that interface with PartitionSort and a hash table.
- Enhancement Three (databases) put SQLite behind the same interface and made it the program's storage, so the catalog now persists between runs.

The code review, the original program, and the three enhanced versions follow this self-assessment, each enhancement with its narrative. Together they cover all five course outcomes, though not equally. The code alone cannot show collaboration, so that outcome rests mainly on the code review and this self-assessment. The narratives record which outcomes I consider partly met.

## Value Proposition

I design interfaces so that storage and algorithms can be replaced without touching the rest of the program. I measure instead of estimating. I test my tests by breaking the code on purpose. And I report where my own design loses. Those are the habits I want to bring to a systems or algorithm engineering role.

Where my work has limits, the narratives record them. I am available to start immediately, and the work in this portfolio is the evidence for the claims in this assessment.

