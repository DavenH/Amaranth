const presets = Array.from(document.querySelectorAll('[data-preset]'))
const player = document.querySelector('audio')
const statusLine = document.querySelector('[role=status]')
const title = document.querySelector('#title')
let current

function start() {
    statusLine.textContent = ''
    player.play().catch(error => {
        if (error.name === 'NotAllowedError') {
            statusLine.textContent = 'Press play to hear this preset.'
        }
    })
}

function select(preset, autoplay) {
    current?.removeAttribute('aria-current')
    current = preset
    current.setAttribute('aria-current', 'true')
    title.textContent = current.querySelector('span').textContent
    document.title = title.textContent + ' · Cycle 2 · Amaranth Audio'
    player.src = 'clips/' + current.dataset.preset + '.mp3'
    statusLine.textContent = ''
    if (autoplay) start()
}

function openLink() {
    const preset = presets.find(button => button.dataset.preset === location.hash.slice(1))
    select(preset || presets[0], Boolean(preset))
}

function playPreset(preset) {
    history.replaceState(null, '', '#' + preset.dataset.preset)
    select(preset, true)
}

for (const preset of presets) {
    preset.addEventListener('click', () => {
        if (preset !== current) playPreset(preset)
        else if (player.paused) start()
        else player.pause()
    })
}

player.addEventListener('playing', () => { statusLine.textContent = '' })
player.addEventListener('error', () => {
    statusLine.textContent = 'This clip could not load. Try another preset or refresh the page.'
})
player.addEventListener('ended', () => {
    const next = presets[presets.indexOf(current) + 1]
    if (next && document.querySelector('#advance').checked) playPreset(next)
})
window.addEventListener('hashchange', openLink)
openLink()
