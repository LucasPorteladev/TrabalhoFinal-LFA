const raio = 28;

// Reconhece os mesmos rótulos de λ usados pelo leitor em C.
export function transicaoVazia(simbolo) {
    return ['e', 'λ', 'ε'].includes(simbolo) || ['eps', 'epsilon', 'lambda'].includes(simbolo.toLowerCase());
}

// Padroniza o rótulo de λ e torna os símbolos com espaços visíveis.
export function rotuloSimbolo(simbolo) {
    if (transicaoVazia(simbolo)) return 'λ';
    return /\s/u.test(simbolo) ? JSON.stringify(simbolo) : simbolo;
}

// Prepara as colunas do diagrama a partir dos caminhos no autômato.
function agrupar(automato) {
    // Cada estado declarado começa com uma lista vazia de destinos.
    const vizinhos = new Map(automato.estados.map(estado => [estado, []]));
    for (const [origem, destino] of automato.transicoes) vizinhos.get(origem).push(destino);
    const fila = [...automato['estados-iniciais']];
    // Todos os iniciais são pontos de partida e têm distância zero.
    const distancias = new Map(fila.map(estado => [estado, 0]));
    // A busca em largura encontra a menor distância a partir dos iniciais.
    for (let i = 0; i < fila.length; i += 1) {
        for (const destino of vizinhos.get(fila[i])) {
            if (distancias.has(destino)) continue;
            fila.push(destino);
            distancias.set(destino, distancias.get(fila[i]) + 1);
        }
    }
    const maximo = Math.max(...distancias.values());
    const grupos = [];
    for (const estado of automato.estados) {
        // Os estados inalcançáveis ficam na última coluna.
        const grupo = distancias.get(estado) ?? maximo + 1;
        (grupos[grupo] ??= []).push(estado);
    }
    return grupos;
}

// Orienta a ponta da seta pelo último trecho da aresta.
function seta(ctx, ponta, direcao) {
    const angulo = Math.atan2(direcao.y, direcao.x);
    ctx.beginPath();
    ctx.moveTo(ponta.x, ponta.y);
    ctx.lineTo(ponta.x - 10 * Math.cos(angulo - .45), ponta.y - 10 * Math.sin(angulo - .45));
    ctx.lineTo(ponta.x - 10 * Math.cos(angulo + .45), ponta.y - 10 * Math.sin(angulo + .45));
    ctx.closePath();
    ctx.fillStyle = ctx.strokeStyle;
    ctx.fill();
}

// Limita o rótulo por pontos de código e acrescenta reticências ao encurtá-lo.
function abreviar(texto, limite) {
    const caracteres = Array.from(texto);
    return caracteres.length <= limite ? texto : `${caracteres.slice(0, limite - 1).join('')}…`;
}

// Mede o rótulo abreviado e desenha um fundo para separá-lo da aresta.
function etiqueta(ctx, texto, x, y) {
    ctx.font = '600 13px system-ui, sans-serif';
    const rotulo = abreviar(texto, 27);
    const largura = ctx.measureText(rotulo).width + 16;
    ctx.fillStyle = '#fff';
    ctx.strokeStyle = '#dce0fa';
    ctx.lineWidth = 1;
    ctx.beginPath();
    ctx.roundRect(x - largura / 2, y - 11, largura, 22, 6);
    ctx.fill();
    ctx.stroke();
    ctx.fillStyle = '#434ba5';
    ctx.textAlign = 'center';
    ctx.textBaseline = 'middle';
    ctx.fillText(rotulo, x, y);
}

// Desenha a transição entre dois estados ou um laço quando eles coincidem.
function aresta(ctx, a, b, simbolos, dupla) {
    ctx.strokeStyle = '#747dcc';
    ctx.lineWidth = 1.7;
    ctx.beginPath();
    if (a === b) {
        // Gira o laço para o lado quando a posição do estado exige.
        const rotacionar = (x, y) => a.lacoLateral ? {x: a.x - y, y: a.y + x} : {x: a.x + x, y: a.y + y};
        const inicio = rotacionar(-17, -24);
        const controle1 = rotacionar(-58, -96);
        const controle2 = rotacionar(58, -96);
        const fim = rotacionar(17, -24);
        const rotulo = rotacionar(0, -91);
        ctx.moveTo(inicio.x, inicio.y);
        ctx.bezierCurveTo(controle1.x, controle1.y, controle2.x, controle2.y, fim.x, fim.y);
        ctx.stroke();
        seta(ctx, fim, {x: fim.x - controle2.x, y: fim.y - controle2.y});
        etiqueta(ctx, simbolos, rotulo.x, rotulo.y);
        return;
    }

    const dx = b.x - a.x, dy = b.y - a.y;
    const distancia = Math.hypot(dx, dy);
    const desvio = dupla ? 62 : (Math.abs(dx) > 250 ? 54 : 0);
    const c = {x: (a.x + b.x) / 2 - dy / distancia * desvio, y: (a.y + b.y) / 2 + dx / distancia * desvio};
    const entrada = Math.atan2(c.y - a.y, c.x - a.x);
    const saida = Math.atan2(b.y - c.y, b.x - c.x);
    const inicio = {x: a.x + raio * Math.cos(entrada), y: a.y + raio * Math.sin(entrada)};
    const fim = {x: b.x - (raio + 2) * Math.cos(saida), y: b.y - (raio + 2) * Math.sin(saida)};
    ctx.moveTo(inicio.x, inicio.y);
    ctx.quadraticCurveTo(c.x, c.y, fim.x, fim.y);
    ctx.stroke();
    seta(ctx, fim, {x: fim.x - c.x, y: fim.y - c.y});
    etiqueta(ctx, simbolos, (inicio.x + 2 * c.x + fim.x) / 4, (inicio.y + 2 * c.y + fim.y) / 4 - 15);
}

// Desenha o estado com seta de entrada quando inicial e contorno duplo quando final.
function estado(ctx, nome, ponto, inicial, final) {
    const {x, y} = ponto;
    if (inicial) {
        const ponta = {x: x - raio - 3, y};
        ctx.strokeStyle = '#434bc0';
        ctx.lineWidth = 2;
        ctx.beginPath();
        ctx.moveTo(x - 66, y);
        ctx.lineTo(ponta.x, y);
        ctx.stroke();
        seta(ctx, ponta, {x: 1, y: 0});
    }
    ctx.strokeStyle = '#4d55ba';
    ctx.lineWidth = 2;
    ctx.fillStyle = final ? '#e6e9ff' : '#fff';
    ctx.beginPath();
    ctx.arc(x, y, raio, 0, 2 * Math.PI);
    ctx.fill();
    ctx.stroke();
    if (final) {
        ctx.beginPath();
        ctx.arc(x, y, raio - 5, 0, 2 * Math.PI);
        ctx.lineWidth = 1;
        ctx.stroke();
    }
    ctx.font = '700 14px system-ui, sans-serif';
    ctx.fillStyle = '#293479';
    ctx.textAlign = 'center';
    ctx.textBaseline = 'middle';
    ctx.fillText(abreviar(nome, 6), x, y, 43);
}

// Posiciona os estados e desenha as arestas antes dos nós.
export function desenhar(canvas, automato, larguraVisivel) {
    const grupos = agrupar(automato);
    const largura = Math.max(larguraVisivel, grupos.length * 150 + 76);
    // A coluna com mais estados determina a altura necessária.
    const altura = Math.max(324, 120 + Math.max(...grupos.map(grupo => grupo.length)) * 104);
    const escala = Math.min(devicePixelRatio || 1, 1.5);
    canvas.width = Math.round(largura * escala);
    canvas.height = Math.round(altura * escala);
    canvas.style.width = `${largura}px`;
    canvas.style.height = `${altura}px`;
    const ctx = canvas.getContext('2d');
    ctx.scale(escala, escala);

    const pontos = new Map();
    // Distribui as colunas ao longo da largura disponível.
    grupos.forEach((grupo, coluna) => {
        const x = grupos.length === 1 ? largura / 2 : 88 + coluna * (largura - 215) / (grupos.length - 1);
        // Centraliza verticalmente os estados de cada coluna.
        grupo.forEach((nome, linha) => pontos.set(nome, {
            x, y: altura / 2 + 15 + (linha - (grupo.length - 1) / 2) * 104, lacoLateral: linha > 0,
        }));
    });
    // Uma seta reúne os símbolos de transições com a mesma origem e destino.
    const arestas = new Map();
    for (const [origem, destino, simbolo] of automato.transicoes) {
        const chave = JSON.stringify([origem, destino]);
        if (!arestas.has(chave)) arestas.set(chave, {origem, destino, simbolos: new Set()});
        arestas.get(chave).simbolos.add(rotuloSimbolo(simbolo));
    }
    for (const {origem, destino, simbolos} of arestas.values()) {
        aresta(ctx, pontos.get(origem), pontos.get(destino), [...simbolos].join(', '), arestas.has(JSON.stringify([destino, origem])));
    }
    for (const nome of automato.estados) {
        estado(ctx, nome, pontos.get(nome), automato['estados-iniciais'].includes(nome), automato['estados-finais'].includes(nome));
    }
}
