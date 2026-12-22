#!/usr/bin/env node
import { execFile, spawnSync } from 'node:child_process'
import { mkdtempSync, readdirSync, rmSync } from 'node:fs'
import { tmpdir } from 'node:os'
import path from 'node:path'
import process from 'node:process'
import { promisify } from 'node:util'

const run = promisify(execFile)
const root = path.resolve(import.meta.dirname, '..')
const compiler = process.env.CXX ?? 'c++'
const flags = [
  '-std=c++17',
  '-O2',
  '-Wall',
  '-Wextra',
  '-Werror',
  '-fsanitize=address,undefined',
  '-fno-sanitize-recover=all',
]

const sources = ['cpp', 'cpp/tests'].flatMap((directory) =>
  readdirSync(path.join(root, directory))
    .filter((name) => name.endsWith('.cpp'))
    .map((name) => path.join(root, directory, name))
)

const output = mkdtempSync(path.join(tmpdir(), 'guidance-core-'))
try {
  const objects = await Promise.all(
    sources.map(async (source, index) => {
      const object = path.join(output, `${index}.o`)
      await run(compiler, [...flags, '-c', source, '-o', object])
      return object
    })
  )
  const binary = path.join(output, 'core-tests')
  await run(compiler, [...flags, ...objects, '-o', binary])
  process.exitCode = spawnSync(binary, { stdio: 'inherit' }).status ?? 1
} catch (error) {
  console.error(error.stderr ?? error)
  process.exitCode = 1
} finally {
  rmSync(output, { recursive: true, force: true })
}
